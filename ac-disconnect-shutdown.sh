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
#   - Monitors a configurable Linux power-supply interface.
#   - Defaults to the generic aggregated AC power interface.
#   - Can alternatively monitor an individual USB-C power-supply interface.
#   - Boot with configured power source connected:
#       Arm shutdown trigger.
#   - Boot without configured power source connected:
#       Keep running; do not shut down.
#   - Configured power source connected while running without power:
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
#   - Service startup logs initial power-source and lid states.
#   - Every change in armed status is logged.
#   - Power disconnection and grace period events are logged.
#   - Cancelled shutdowns are logged.
#   - Shutdown events are logged.
#   - Logs are available through journalctl.
#
# REQUIREMENTS:
#   - Linux power-supply sysfs interface.
#   - Lid state exposed through:
#       /proc/acpi/button/lid/
#   - systemd
#
###############################################################################


###############################################################################
# CONFIGURATION
###############################################################################

# Number of seconds to wait after power-source disconnection before shutdown.

AC_GRACE_PERIOD=5

# Monitoring interval in seconds.

POLL_INTERVAL=0.5

# Logging identifier.

TAG="ac-disconnect-shutdown"


# Power-supply interface used to detect external power.
#
# GENERIC LINUX DEFAULT:
#
# Uses the aggregated AC power interface.
# This may report connected when ANY USB-C power source supplies the laptop.
#
#AC_POWER_STATUS_FILE="/sys/class/power_supply/AC/online"
#
# THINKPAD X1 CARBON GEN 13:
#
# To monitor only the usual charging port, replace the path above with:
#
AC_POWER_STATUS_FILE="/sys/class/power_supply/ucsi-source-psy-USBC000:002/online"
#
# This monitors that individual USB-C port rather than the aggregated AC state.
#
# IMPORTANT:
# The selected interface determines what the script considers its primary
# power source. Other power sources are ignored only when using an interface
# that represents a specific port.
#
# The interface must exist and be readable on the target laptop.


###############################################################################
# LOGGING FUNCTION
###############################################################################

log() {
    logger -t "$TAG" "$1"
}


###############################################################################
# POWER SOURCE DETECTION
###############################################################################

# Check whether the configured power source is connected.
#
# The interface is selected through AC_POWER_STATUS_FILE.
#
# Values:
#   1 = Configured power source connected.
#   0 = Configured power source disconnected.
#
# If the interface is missing or unreadable, treat it as disconnected.
#
# By default, the script uses the generic aggregated AC interface.
# Alternatively, an individual USB-C power-supply interface can be configured.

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
# Starting the laptop without the configured power source connected does not
# trigger a shutdown.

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
    # CONFIGURED POWER SOURCE MONITORING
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
