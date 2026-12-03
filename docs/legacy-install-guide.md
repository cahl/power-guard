# Legacy standalone installation guide

> Historical reference only. These instructions describe the original Ubuntu/GNOME-specific standalone installation. They are not instructions for installing the new Power Guard package.

The original guide is preserved below from the repository's pre-refactor README. The root-level `ac-disconnect-shutdown.sh` also remains in the repository unchanged as the known-working standalone script.

---

# AI-SLOP FROM CHATGPT, BUT AUDITED, TESTED AND WORKS.

# Ubuntu 26.04 — AC Disconnect and Lid Shutdown

This guide installs the final AC-disconnect and laptop-lid shutdown solution, its systemd service, a GNOME application-menu toggle, and a GNOME Executor status indicator.

## 1. Behaviour

The service monitors two independent shutdown triggers.

### AC power monitoring

- Monitors a configurable Linux power-supply interface.
- By default, uses the generic aggregated AC interface at `/sys/class/power_supply/AC/online`.
- The configured interface can instead point to an individual USB-C power-supply interface, allowing a specific USB-C port to be monitored.
- If the service starts while the configured power source is connected, the AC-disconnect shutdown trigger is armed.
- If the service starts while the configured power source is disconnected, the trigger remains disarmed until that source is connected while the service is running.
- When the configured power source is disconnected, a configurable grace period of 5 seconds begins.
- If the configured power source is restored during the countdown, the countdown is cancelled.
- If the configured power source remains disconnected after the grace period, the laptop shuts down.
- The script monitors only the interface selected in `AC_POWER_STATUS_FILE`. Whether other USB-C power sources affect detection depends on the selected interface. The generic aggregated AC interface may report online when power is supplied through any USB-C port; an individual port interface monitors only that port.

### Laptop lid monitoring

- If the service starts with the lid open, the lid-close shutdown trigger is armed.
- When the lid transitions from open to closed, the laptop shuts down immediately.
- The systemd service uses `systemd-inhibit` to block the default lid-switch handling while the monitor is running.
- When the service is stopped or disabled, the inhibitor is released and normal Ubuntu lid handling resumes.

## 2. Install the shutdown script

Create the file:

```bash
sudo nano /usr/local/sbin/ac-disconnect-shutdown
```

Paste the following:

```bash
#!/bin/bash

###############################################################################
# AC Power and Laptop Lid Shutdown Monitor
#
# Automatically shuts down the laptop when:
#   1. The configured external power source is disconnected for longer than
#      the configured grace period.
#   2. The laptop lid transitions from open to closed.
#
# BEHAVIOUR:
#
# AC POWER:
#   - Monitors the interface configured in AC_POWER_STATUS_FILE.
#   - Defaults to the generic aggregated AC power interface.
#   - Can be configured to monitor an individual USB-C power-supply port.
#   - Boot with the configured power source connected:
#       Arm shutdown trigger.
#   - Boot without the configured power source:
#       Keep running; do not shut down.
#   - Configured power source connected while running on battery:
#       Arm shutdown trigger; do not shut down.
#   - Configured power source disconnected after being connected:
#       Start configurable grace period.
#   - Configured power source restored during grace period:
#       Cancel shutdown countdown.
#   - Configured power source remains disconnected after grace period:
#       Initiate systemctl poweroff.
#
# LID:
#   - Boot with lid open:
#       Arm shutdown trigger.
#   - Boot with lid closed:
#       Keep running; do not shut down.
#   - Lid closes after previously being open:
#       Immediately initiate systemctl poweroff.
#   - Lid opens:
#       Arm lid shutdown trigger for the next closure.
#
# GENERAL:
#   - Both triggers operate independently.
#   - AC grace period is non-blocking.
#   - Lid monitoring remains active during the AC grace period.
#   - Stopping this service disables both shutdown triggers.
#   - State is kept in memory and resets on every boot/service restart.
#   - Power and lid states are polled every 500 milliseconds.
#
# LOGGING:
#   - Service startup logs initial AC and lid states.
#   - Every change in armed status is logged.
#   - AC disconnection and grace period events are logged.
#   - Cancelled shutdowns are logged.
#   - Shutdown events are logged.
#   - Logs are available through journalctl.
#
# REQUIREMENTS:
#   - Configured power-supply state exposed through a readable sysfs
#     online attribute, normally under /sys/class/power_supply/
#   - Lid state exposed through:
#       /proc/acpi/button/lid/
#   - systemd
#
###############################################################################


###############################################################################
# CONFIGURATION
###############################################################################

# Number of seconds to wait after the configured power source is disconnected.

AC_GRACE_PERIOD=5

# Monitoring interval in seconds.

POLL_INTERVAL=0.5

# Power-supply interface used to detect external power.
#
# GENERIC LINUX DEFAULT:
#
# Uses the aggregated AC power interface.
# This may report connected when ANY USB-C power source supplies the laptop.
#
AC_POWER_STATUS_FILE="/sys/class/power_supply/AC/online"
#
# THINKPAD X1 CARBON GEN 13:
#
# To monitor only the usual charging port, replace the path above with:
#
# AC_POWER_STATUS_FILE="/sys/class/power_supply/ucsi-source-psy-USBC000:002/online"
#
# This monitors that individual USB-C port rather than the aggregated AC state.
#
# IMPORTANT:
# The selected interface determines what the script considers its primary
# power source. Other power sources are ignored only when using an interface
# that represents a specific port.
#
# The interface must exist and be readable on the target laptop.

# Logging identifier.

TAG="ac-disconnect-shutdown"


###############################################################################
# LOGGING FUNCTION
###############################################################################

log() {
    logger -t "$TAG" "$1"
}


###############################################################################
# AC POWER DETECTION
###############################################################################

# Check whether the configured external power source is connected.
#
# The selected sysfs interface determines which power source is monitored.
#
# The default /sys/class/power_supply/AC/online interface is generally an
# aggregated AC state and may report online when power is supplied through
# any USB-C port.
#
# A specific USB-C port can instead be monitored by setting
# AC_POWER_STATUS_FILE to that port's online attribute.
#
# Values:
#   1 = Configured power source connected.
#   0 = Configured power source disconnected.
#
# If the configured file is missing or unreadable, the source is treated
# as disconnected.

ac_online() {

    local ac_status="$AC_POWER_STATUS_FILE"

    if [[ -r "$ac_status" ]] && [[ "$(cat "$ac_status")" == "1" ]]; then
        return 0
    fi

    return 1
}


###############################################################################
# LID STATE DETECTION
###############################################################################

lid_closed() {

    for lid in /proc/acpi/button/lid/*/state; do

        [ -r "$lid" ] || continue

        if grep -q "closed" "$lid"; then
            return 0
        fi

    done

    return 1
}


###############################################################################
# INITIAL STATE
###############################################################################

# Initialise AC state.
#
# The shutdown trigger is armed only if the configured power source is
# connected when the service starts.
#
# Starting the laptop on battery does not trigger a shutdown.

if ac_online; then
    ac_armed=1
else
    ac_armed=0
fi


# Initialise lid state.
#
# Only trigger on a subsequent open -> closed transition.

if lid_closed; then
    lid_armed=0
else
    lid_armed=1
fi


# AC grace period state.
#
# Empty means no shutdown countdown is currently running.

ac_shutdown_deadline=""


# Log initial monitoring state.

log "Service started."
log "Monitoring configured power source: $AC_POWER_STATUS_FILE"
log "Power-source detection follows the selected sysfs interface."
log "AC shutdown trigger: $([ "$ac_armed" -eq 1 ] && echo ARMED || echo DISARMED)"
log "Lid shutdown trigger: $([ "$lid_armed" -eq 1 ] && echo ARMED || echo DISARMED)"
log "AC grace period: ${AC_GRACE_PERIOD} seconds."
log "Polling interval: ${POLL_INTERVAL} seconds."


###############################################################################
# MONITORING LOOP
###############################################################################

while true; do


    ###########################################################################
    # LID MONITORING
    ###########################################################################

    if lid_closed; then

        if [ "$lid_armed" -eq 1 ]; then

            log "Lid shutdown trigger activated: lid changed from open to closed."
            log "Initiating system shutdown."

            exec /usr/bin/systemctl poweroff

        fi

    elif [ "$lid_armed" -eq 0 ]; then

        lid_armed=1

        log "Lid shutdown trigger ARMED: lid opened."

    fi


    ###########################################################################
    # CONFIGURED POWER-SOURCE MONITORING
    ###########################################################################

    if ac_online; then

        # Configured power source connected.

        if [ "$ac_armed" -eq 0 ]; then

            ac_armed=1

            log "AC shutdown trigger ARMED: configured power source connected."

        fi


        # Cancel any pending shutdown countdown.

        if [ -n "$ac_shutdown_deadline" ]; then

            ac_shutdown_deadline=""

            log "Configured power source restored."
            log "AC shutdown countdown cancelled."

        fi

    else

        # Configured power source disconnected.

        if [ "$ac_armed" -eq 1 ]; then

            # Start grace period if one isn't already running.

            if [ -z "$ac_shutdown_deadline" ]; then

                ac_shutdown_deadline=$((SECONDS + AC_GRACE_PERIOD))

                log "Configured power source disconnected."
                log "Starting ${AC_GRACE_PERIOD}-second grace period."

            fi


            # Check whether grace period has expired.

            if (( SECONDS >= ac_shutdown_deadline )); then

                log "Configured power source still disconnected after grace period."
                log "Initiating system shutdown."

                exec /usr/bin/systemctl poweroff

            fi

        fi

    fi


    ###########################################################################
    # POLLING DELAY
    ###########################################################################

    sleep "$POLL_INTERVAL"

done
```
Save and exit, then make it executable:

```bash
sudo chmod 755 /usr/local/sbin/ac-disconnect-shutdown
```

## 3. Create and enable the systemd service

Create the service file:

```bash
sudo nano /etc/systemd/system/ac-disconnect-shutdown.service
```

Paste:

```ini
[Unit]
Description=AC Power and Laptop Lid Shutdown Monitor
Documentation=man:systemd-inhibit(1)
After=multi-user.target

[Service]
Type=simple
ExecStart=/usr/bin/systemd-inhibit --what=handle-lid-switch --who=AC-Lid-Shutdown --why=Custom-lid-shutdown-monitor --mode=block /usr/local/sbin/ac-disconnect-shutdown
Restart=on-failure
RestartSec=2

[Install]
WantedBy=multi-user.target
```

Load the service and enable it at boot:

```bash
sudo systemctl daemon-reload
sudo systemctl enable --now ac-disconnect-shutdown.service
```

Verify the service:

```bash
systemctl status ac-disconnect-shutdown.service
```

Verify that the lid-switch inhibitor is active:

```bash
systemd-inhibit --list
```

Look for the inhibitor owned by `AC-Lid-Shutdown`.

## 4. Add a GNOME application-menu toggle

The menu launcher below starts or stops the service and prompts for authentication using `pkexec`.

Create the toggle script:

```bash
mkdir -p ~/.local/bin
nano ~/.local/bin/toggle-ac-shutdown
```

Paste:

```bash
#!/usr/bin/env bash

SERVICE="ac-disconnect-shutdown.service"

if systemctl is-active --quiet "$SERVICE"; then
    pkexec systemctl stop "$SERVICE"
else
    pkexec systemctl start "$SERVICE"
fi
```

Make it executable:

```bash
chmod 755 ~/.local/bin/toggle-ac-shutdown
```

Create the application launcher:

```bash
mkdir -p ~/.local/share/applications
nano ~/.local/share/applications/ac-shutdown-toggle.desktop
```

Paste:

```ini
[Desktop Entry]
Type=Application
Name=Toggle AC and Lid Shutdown
Comment=Enable or disable AC and lid shutdown protection
Exec=/home/REPLACE_WITH_YOUR_USERNAME/.local/bin/toggle-ac-shutdown
Icon=system-shutdown
Terminal=false
Categories=Utility;
```

Replace `REPLACE_WITH_YOUR_USERNAME` with your Linux username. Find it with:

```bash
whoami
```

Update the application database if the command is installed:

```bash
update-desktop-database ~/.local/share/applications
```

Search for **Toggle AC and Lid Shutdown** in the GNOME applications menu.

## 5. Add a GNOME Executor top-bar status indicator

This section assumes GNOME Executor is already installed and enabled.

Create the status script:

```bash
nano ~/.local/bin/ac-shutdown-status
```

Paste:

```bash
#!/usr/bin/env bash

SERVICE="ac-disconnect-shutdown.service"

if systemctl is-active --quiet "$SERVICE"; then
    echo "POWER GUARD: ON"
elif systemctl is-enabled --quiet "$SERVICE"; then
    echo "POWER GUARD: OFF"
else
    echo "POWER GUARD: DISABLED"
fi
```

Make it executable:

```bash
chmod 755 ~/.local/bin/ac-shutdown-status
```

### Configure GNOME Executor

1. Open GNOME Executor preferences/settings.
2. Add a new executor command.
3. Set the command to the full path below, replacing the username:

   ```bash
   /home/REPLACE_WITH_YOUR_USERNAME/.local/bin/ac-shutdown-status
   ```

4. Set the refresh/update interval to **2 seconds**.
5. Enable the executor and place it in the GNOME top bar.

The indicator displays:

- `POWER GUARD: ON` — the service is running.
- `POWER GUARD: OFF` — the service is stopped but enabled for automatic startup.
- `POWER GUARD: DISABLED` — the service is not enabled for automatic startup.

## 6. Everyday service commands

Start:

```bash
sudo systemctl start ac-disconnect-shutdown.service
```

Stop:

```bash
sudo systemctl stop ac-disconnect-shutdown.service
```

Restart:

```bash
sudo systemctl restart ac-disconnect-shutdown.service
```

Enable automatic startup:

```bash
sudo systemctl enable ac-disconnect-shutdown.service
```

Disable automatic startup:

```bash
sudo systemctl disable ac-disconnect-shutdown.service
```

Check status:

```bash
systemctl status ac-disconnect-shutdown.service
```

Follow live logs:

```bash
journalctl -f -t ac-disconnect-shutdown
```

Show logs from the current boot:

```bash
journalctl -b -t ac-disconnect-shutdown
```

Show the latest 50 log entries:

```bash
journalctl -t ac-disconnect-shutdown -n 50
```

## 7. Expected behaviour

| Situation | Result |
|---|---|
| Service starts while the configured power source is connected | AC-disconnect shutdown is armed |
| Service starts without the configured power source connected | AC-disconnect shutdown is not armed |
| Configured power source is connected while the service is running | AC-disconnect shutdown becomes armed |
| Configured power source is disconnected after being connected | 5-second shutdown countdown begins |
| Configured power source is restored during countdown | Countdown is cancelled |
| Generic aggregated AC interface is selected and power is supplied through another USB-C port | The aggregated interface may still report online; the countdown may not begin |
| An individual USB-C port interface is selected and power is moved to another port | The monitored port reports offline; the countdown begins |
| Another USB-C power source is connected while an individual port is monitored | It does not cancel the countdown unless it supplies power through the monitored port |
| Service starts with lid open | Lid-close shutdown is armed |
| Service starts with lid closed | Lid-close shutdown is not armed |
| Lid closes while armed | Immediate shutdown |
| Service is stopped or disabled | Lid inhibitor is released; normal Ubuntu lid handling resumes |

## 8. Implementation notes

- **Power-source detection:** Reads the sysfs file configured in `AC_POWER_STATUS_FILE`.
- **Generic default:** `/sys/class/power_supply/AC/online` is the default aggregated AC interface. On some laptops it may report online when power is supplied through any USB-C port.
- **Individual-port configuration:** A laptop that exposes separate USB-C power-supply interfaces can use one of those paths instead. On the tested ThinkPad X1 Carbon Gen 13, the usual charging port was exposed as `/sys/class/power_supply/ucsi-source-psy-USBC000:002/online`. This path is hardware- and system-specific; verify the correct interface on the target laptop before using it.
- **Power-source identity:** The selected interface identifies a power-supply interface or port, not the identity of the physical charger. A power bank connected to the monitored port will also count as connected power.
- **Missing interface:** If the configured file is missing or unreadable, `ac_online()` treats the source as disconnected. If the trigger is armed, this can start the shutdown countdown.
- **Lid detection:** Reads the laptop lid state from `/proc/acpi/button/lid/*/state`.
- **Polling interval:** The script checks the power and lid states every 500 milliseconds.
- **Grace-period timing:** The countdown uses Bash's `SECONDS` variable, which has approximately one-second resolution despite the 500-millisecond polling interval.
- **Shutdown command:** Uses `/usr/bin/systemctl poweroff`.

