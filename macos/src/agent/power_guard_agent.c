/*
 * Power Guard for macOS — privileged protection engine.
 * All configuration is root-owned system preferences in the
 * cloud.eth0.powerguard domain. The service defaults to disabled.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOMessage.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <IOKit/ps/IOPowerSources.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <spawn.h>
#include <syslog.h>
#include "power_guard_logging.h"
#include <unistd.h>
#include <signal.h>
#include "power_guard_usb_ports.h"

extern char **environ;
extern void power_guard_xpc_start(void);

#define PREF_DOMAIN CFSTR("cloud.eth0.powerguard")
#define DEFAULT_GRACE_SECONDS 15
#define SLEEP_ACK_DELAY_SECONDS 10

typedef struct {
    io_connect_t root_port;
    IONotificationPortRef power_notification_port;
    CFRunLoopSourceRef power_source;
    CFRunLoopTimerRef grace_timer;
    CFAbsoluteTime grace_deadline;
    CFRunLoopTimerRef sleep_ack_timer;
    CFRunLoopTimerRef maintenance_timer;
    intptr_t sleep_notification_id;
    bool sleep_ack_pending;
    CFAbsoluteTime next_config_check;
    bool power_enabled;
    bool lid_enabled;
    bool armed;
    bool on_ac;
    bool shutdown_started;
    bool diagnostic_mode;
    bool configuration_loaded;
    int usb_port_selection; /* 0=any, 1..N=detected controller index + 1 */
    int selected_port_state;
    unsigned int grace_seconds;
} Guard;

static Guard guard;

bool power_guard_power_armed(void) {
    return guard.power_enabled && guard.armed;
}

bool power_guard_lid_armed(void) {
    return guard.lid_enabled;
}

int64_t power_guard_grace_remaining(void) {
    if (guard.grace_timer == NULL || guard.grace_deadline <= 0) return 0;
    double remaining = guard.grace_deadline - CFAbsoluteTimeGetCurrent();
    if (remaining <= 0) return 0;
    int64_t seconds = (int64_t)remaining;
    return (double)seconds < remaining ? seconds + 1 : seconds;
}
static volatile sig_atomic_t reload_requested = 0;
static volatile sig_atomic_t stop_requested = 0;

static void signal_handler(int signal_number) {
    if (signal_number == SIGHUP) reload_requested = 1;
    else if (signal_number == SIGINT || signal_number == SIGTERM) stop_requested = 1;
}

static bool install_signal_handlers(void) {
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = signal_handler;
    sigemptyset(&action.sa_mask);
    return sigaction(SIGHUP, &action, NULL) == 0 &&
           sigaction(SIGINT, &action, NULL) == 0 &&
           sigaction(SIGTERM, &action, NULL) == 0;
}

static void log_message(int priority, const char *message) {
    power_guard_log(priority, "%s", message);
}

static bool read_boolean(CFStringRef key, bool fallback) {
    CFPropertyListRef value = CFPreferencesCopyValue(key, PREF_DOMAIN, kCFPreferencesAnyUser, kCFPreferencesAnyHost);
    bool result = fallback;
    if (value != NULL && CFGetTypeID(value) == CFBooleanGetTypeID())
        result = CFBooleanGetValue((CFBooleanRef)value);
    if (value != NULL) CFRelease(value);
    return result;
}

static int read_usb_port_selection(void) {
    CFPropertyListRef value = CFPreferencesCopyValue(CFSTR("USBPortSelection"), PREF_DOMAIN, kCFPreferencesAnyUser, kCFPreferencesAnyHost);
    long selection = 0;
    if (value != NULL && CFGetTypeID(value) == CFNumberGetTypeID())
        CFNumberGetValue((CFNumberRef)value, kCFNumberLongType, &selection);
    if (value != NULL) CFRelease(value);
    if (selection < 0 || selection > 64) selection = 0;
    return (int)selection;
}

static unsigned int read_grace_seconds(void) {
    CFPropertyListRef value = CFPreferencesCopyValue(CFSTR("GracePeriodSeconds"), PREF_DOMAIN, kCFPreferencesAnyUser, kCFPreferencesAnyHost);
    long seconds = DEFAULT_GRACE_SECONDS;
    if (value != NULL && CFGetTypeID(value) == CFNumberGetTypeID())
        CFNumberGetValue((CFNumberRef)value, kCFNumberLongType, &seconds);
    if (value != NULL) CFRelease(value);
    if (seconds < 0) seconds = 0;
    if (seconds > 3600) seconds = 3600;
    return (unsigned int)seconds;
}

static const char *power_source_name(void) {
    CFTypeRef info = IOPSCopyPowerSourcesInfo();
    if (info == NULL) return "Unavailable";
    CFStringRef source = IOPSGetProvidingPowerSourceType(info);
    const char *name = "Unavailable";
    if (source != NULL && CFGetTypeID(source) == CFStringGetTypeID()) {
        if (CFStringCompare(source, CFSTR(kIOPMACPowerKey), 0) == kCFCompareEqualTo)
            name = "AC Power";
        else if (CFStringCompare(source, CFSTR(kIOPMBatteryPowerKey), 0) == kCFCompareEqualTo)
            name = "Battery Power";
        else if (CFStringCompare(source, CFSTR(kIOPMUPSPowerKey), 0) == kCFCompareEqualTo)
            name = "UPS Power";
    }
    CFRelease(info);
    return name;
}

static bool clamshell_closed_for_this_sleep(void) {
    io_service_t root = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("IOPMrootDomain"));
    if (root == IO_OBJECT_NULL) return false;

    CFTypeRef lid = IORegistryEntryCreateCFProperty(
        root, CFSTR("AppleClamshellState"), kCFAllocatorDefault, 0);
    CFTypeRef reason = IORegistryEntryCreateCFProperty(
        root, CFSTR("Last Sleep Reason"), kCFAllocatorDefault, 0);

    bool closed = false;
    bool clamshell_reason = false;
    if (lid != NULL && CFGetTypeID(lid) == CFBooleanGetTypeID())
        closed = CFBooleanGetValue((CFBooleanRef)lid);
    if (reason != NULL && CFGetTypeID(reason) == CFStringGetTypeID())
        clamshell_reason = CFStringCompare((CFStringRef)reason,
                                            CFSTR("Clamshell Sleep"), 0) == kCFCompareEqualTo;

    if (lid != NULL) CFRelease(lid);
    if (reason != NULL) CFRelease(reason);
    IOObjectRelease(root);

    /* Fail closed: require both independent observations to agree. */
    return closed && clamshell_reason;
}

static void request_orderly_shutdown(const char *reason) {
    if (guard.diagnostic_mode) {
        power_guard_log(LOG_NOTICE, "DIAGNOSTIC ONLY: shutdown request blocked: %s", reason);
        return;
    }
    if (guard.shutdown_started) return;
    guard.shutdown_started = true;
    log_message(LOG_WARNING, reason);

    pid_t child = 0;
    char *const arguments[] = { "/sbin/shutdown", "-h", "now", NULL };
    int result = posix_spawn(&child, arguments[0], NULL, NULL, arguments, environ);
    if (result != 0) {
        guard.shutdown_started = false;
        power_guard_log(LOG_ERR, "Could not launch orderly shutdown: %s", strerror(result));
        return;
    }
    power_guard_log(LOG_NOTICE, "Orderly shutdown command launched (pid %d)", (int)child);
}

static void cancel_grace_period(const char *reason) {
    guard.grace_deadline = 0;
    if (guard.grace_timer == NULL) return;
    CFRunLoopTimerInvalidate(guard.grace_timer);
    CFRelease(guard.grace_timer);
    guard.grace_timer = NULL;
    log_message(LOG_NOTICE, reason);
}

static void grace_period_expired(CFRunLoopTimerRef timer, void *context) {
    (void)timer; (void)context;
    CFRunLoopTimerRef owned = guard.grace_timer;
    guard.grace_timer = NULL;
    guard.grace_deadline = 0;
    if (owned != NULL) CFRelease(owned);
    if (guard.power_enabled && guard.armed && !guard.on_ac)
        request_orderly_shutdown(guard.usb_port_selection == 0
            ? "AC power grace period expired; requesting shutdown."
            : "Selected power connector grace period expired; requesting shutdown.");
}

static void start_grace_period(void) {
    if (!guard.power_enabled || !guard.armed || guard.on_ac || guard.grace_timer != NULL)
        return;
    if (guard.grace_seconds == 0) {
        request_orderly_shutdown(guard.usb_port_selection == 0
            ? "AC power disconnected; zero-second grace period configured; requesting immediate shutdown."
            : "Selected power connector disconnected; zero-second grace period configured; requesting immediate shutdown.");
        return;
    }
    power_guard_log(LOG_WARNING, "%s disconnected; starting %u-second grace period", guard.usb_port_selection == 0 ? "AC power" : "Selected power connector", guard.grace_seconds);
    guard.grace_deadline = CFAbsoluteTimeGetCurrent() + guard.grace_seconds;
    guard.grace_timer = CFRunLoopTimerCreate(
        kCFAllocatorDefault, guard.grace_deadline,
        0, 0, 0, grace_period_expired, NULL);
    if (guard.grace_timer == NULL) {
        /* A local resource failure must never cause an unsolicited shutdown. */
        guard.grace_deadline = 0;
        log_message(LOG_CRIT, "Could not create grace timer; protection is temporarily unable to enforce the configured grace period. No shutdown will be attempted.");
        return;
    }
    CFRunLoopAddTimer(CFRunLoopGetCurrent(), guard.grace_timer, kCFRunLoopDefaultMode);
}

static void update_selected_port(void) {
    if (guard.usb_port_selection == 0) return;
    int count = power_guard_usb_port_count();
    int state = (count < 0 || guard.usb_port_selection > count)
        ? -1 : power_guard_usb_port_powered(guard.usb_port_selection);
    if (state < 0) {
        if (guard.selected_port_state != -1)
            log_message(LOG_WARNING, "Selected power connector state is unavailable; cancelling any countdown and disarming until the selected connector is observed powered again.");
        guard.selected_port_state = -1;
        guard.armed = false;
        guard.on_ac = false;
        cancel_grace_period("Selected power connector information became unavailable; grace period cancelled.");
        return;
    }
    if (state == guard.selected_port_state) return;
    guard.selected_port_state = state;
    char connector_name[64];
    const char *connector = power_guard_usb_port_label(
        guard.usb_port_selection, connector_name, sizeof(connector_name)) == 0
        ? connector_name : "Selected power connector";
    power_guard_log(LOG_NOTICE, "%s is now %s.", connector,
           state ? "powered" : "not powered");
    if (state) {
        bool was_armed = guard.armed;
        guard.on_ac = true;
        guard.armed = true;
        if (!was_armed && guard.power_enabled)
            power_guard_log(LOG_NOTICE, "Power-source protection ARMED; %s is powered and being monitored.", connector);
        cancel_grace_period("Selected power connector restored; grace period cancelled.");
    } else {
        guard.on_ac = false;
        if (guard.armed) start_grace_period();
        else log_message(LOG_NOTICE, "Selected power connector is not powered; protection remains disarmed until that connector is detected powered.");
    }
}

static void power_source_changed(void *context) {
    (void)context;
    if (guard.usb_port_selection != 0) { update_selected_port(); return; }
    const char *source = power_source_name();
    bool now_ac = strcmp(source, "AC Power") == 0;
    bool now_battery = strcmp(source, "Battery Power") == 0;
    power_guard_log(LOG_NOTICE, "Power source changed: %s", source);
    if (!now_ac && !now_battery) {
        log_message(LOG_WARNING, "Power source is unknown or unsupported; ignoring transition rather than starting a shutdown countdown.");
        return;
    }
    if (now_ac) {
        bool was_armed = guard.armed;
        guard.on_ac = true;
        guard.armed = true;
        if (!was_armed && guard.power_enabled)
            log_message(LOG_NOTICE, "Power-source protection ARMED; AC power detected.");
        cancel_grace_period("AC restored; grace period cancelled.");
    } else {
        guard.on_ac = false;
        if (guard.armed) start_grace_period();
        else log_message(LOG_NOTICE, "On battery at startup; power-source protection remains disarmed until AC is detected.");
    }
}

static void acknowledge_sleep(CFRunLoopTimerRef timer, void *context) {
    (void)timer; (void)context;
    CFRunLoopTimerRef owned = guard.sleep_ack_timer;
    guard.sleep_ack_timer = NULL;
    IOReturn result = IOAllowPowerChange(guard.root_port, guard.sleep_notification_id);
    guard.sleep_ack_pending = false;
    power_guard_log(result == kIOReturnSuccess ? LOG_NOTICE : LOG_ERR,
           "Sleep acknowledgement returned 0x%x", result);
    if (owned != NULL) {
        CFRunLoopTimerInvalidate(owned);
        CFRelease(owned);
    }
}

static void power_callback(void *refcon, io_service_t service,
                           natural_t message_type, void *message_argument) {
    (void)refcon; (void)service;
    switch (message_type) {
    case kIOMessageCanSystemSleep:
        IOAllowPowerChange(guard.root_port, (intptr_t)message_argument);
        break;
    case kIOMessageSystemWillSleep:
        if (guard.lid_enabled && clamshell_closed_for_this_sleep()) {
            if (guard.diagnostic_mode) {
                log_message(LOG_NOTICE, "DIAGNOSTIC ONLY: physical lid closure detected; shutdown blocked.");
                IOAllowPowerChange(guard.root_port, (intptr_t)message_argument);
                break;
            }
            request_orderly_shutdown("Physical lid closure detected; requesting orderly shutdown.");
            if (guard.sleep_ack_timer == NULL && !guard.sleep_ack_pending) {
                guard.sleep_notification_id = (intptr_t)message_argument;
                CFRunLoopTimerContext context = {0, NULL, NULL, NULL, NULL};
                guard.sleep_ack_timer = CFRunLoopTimerCreate(
                    kCFAllocatorDefault,
                    CFAbsoluteTimeGetCurrent() + SLEEP_ACK_DELAY_SECONDS,
                    0, 0, 0, acknowledge_sleep, &context);
                if (guard.sleep_ack_timer != NULL) {
                    guard.sleep_ack_pending = true;
                    CFRunLoopAddTimer(CFRunLoopGetCurrent(), guard.sleep_ack_timer,
                                      kCFRunLoopDefaultMode);
                } else {
                    log_message(LOG_ERR, "Could not create sleep acknowledgement timer; acknowledging immediately.");
                    IOAllowPowerChange(guard.root_port, guard.sleep_notification_id);
                }
            } else {
                log_message(LOG_WARNING, "A sleep acknowledgement is already pending; acknowledging this additional sleep notification immediately.");
                IOAllowPowerChange(guard.root_port, (intptr_t)message_argument);
            }
        } else {
            IOAllowPowerChange(guard.root_port, (intptr_t)message_argument);
        }
        break;
    default:
        break;
    }
}

static void reload_configuration(void) {
    (void)CFPreferencesSynchronize(PREF_DOMAIN, kCFPreferencesAnyUser, kCFPreferencesAnyHost);
    bool was_power_enabled = guard.power_enabled;
    unsigned int previous_grace = guard.grace_seconds;
    int previous_port = guard.usb_port_selection;
    bool previous_lid_enabled = guard.lid_enabled;
    guard.power_enabled = read_boolean(CFSTR("PowerProtectionEnabled"), false);
    guard.lid_enabled = read_boolean(CFSTR("LidProtectionEnabled"), false);
    guard.grace_seconds = read_grace_seconds();
    guard.usb_port_selection = read_usb_port_selection();
    if (!guard.power_enabled) {
        guard.armed = false;
        cancel_grace_period("Power-source protection disabled.");
    } else if (!was_power_enabled || previous_port != guard.usb_port_selection) {
        if (previous_port != guard.usb_port_selection)
            cancel_grace_period("Power-input selection changed; previous countdown cancelled.");
        if (guard.usb_port_selection == 0) {
            const char *source = power_source_name();
            guard.on_ac = strcmp(source, "AC Power") == 0;
            guard.armed = guard.on_ac;
            guard.selected_port_state = -1;
            power_guard_log(LOG_NOTICE, "Power-source protection enabled for any supported external power source; initial source: %s", source);
        } else {
            guard.selected_port_state = -1;
            int count = power_guard_usb_port_count();
            int state = (count < 0 || guard.usb_port_selection > count)
                ? -1 : power_guard_usb_port_powered(guard.usb_port_selection);
            guard.selected_port_state = state;
            guard.on_ac = state == 1;
            guard.armed = state == 1;
            char connector_name[64];
            const char *connector = power_guard_usb_port_label(
                guard.usb_port_selection, connector_name, sizeof(connector_name)) == 0
                ? connector_name : "Selected power connector";
            power_guard_log(LOG_NOTICE, "Power-source protection enabled for %s; initial state: %s (detected connectors: %d)",
                   connector,
                   state < 0 ? "unknown/unavailable" : (state ? "powered" : "not powered"), count);
        }
    }
    if (guard.grace_timer != NULL && guard.power_enabled &&
        previous_grace != guard.grace_seconds) {
        cancel_grace_period("Grace-period setting changed; restarting countdown with updated duration.");
        if (!guard.on_ac) start_grace_period();
    }
    if (!guard.configuration_loaded) {
        log_message(LOG_NOTICE, "Initial Power Guard configuration loaded.");
        if (!guard.power_enabled) {
            log_message(LOG_NOTICE, "Power-source protection DISABLED at startup.");
        } else if (guard.armed) {
            log_message(LOG_NOTICE, "Power-source protection enabled and ARMED at startup.");
        } else if (guard.usb_port_selection != 0 && guard.selected_port_state < 0) {
            log_message(LOG_NOTICE, "Power-source protection enabled; waiting for selected connector detection. It is not yet armed.");
        } else if (guard.usb_port_selection == 0 &&
                   strcmp(power_source_name(), "Unavailable") == 0) {
            log_message(LOG_NOTICE, "Power-source protection enabled; waiting for initial power-source detection. It is not yet armed.");
        } else {
            log_message(LOG_NOTICE, "Power-source protection enabled but DISARMED at startup; external power must be detected before it can trigger shutdown.");
        }
        log_message(LOG_NOTICE, guard.lid_enabled
            ? "Lid-close protection ENABLED at startup."
            : "Lid-close protection DISABLED at startup.");
        power_guard_log(LOG_NOTICE, "Configured grace period: %u seconds.", guard.grace_seconds);
        if (guard.usb_port_selection == 0) {
            power_guard_log(LOG_NOTICE, "Monitored power input: any supported external power source; current source: %s.",
                   power_source_name());
        } else {
            char connector_name[64];
            const char *connector = power_guard_usb_port_label(
                guard.usb_port_selection, connector_name, sizeof(connector_name)) == 0
                ? connector_name : "Selected power connector";
            power_guard_log(LOG_NOTICE, "Monitored power input: %s; initial state: %s.",
                   connector,
                   guard.selected_port_state < 0 ? "unavailable" :
                   (guard.selected_port_state ? "connected" : "disconnected"));
        }
        guard.configuration_loaded = true;
    } else {
        if (was_power_enabled != guard.power_enabled)
            log_message(LOG_NOTICE, guard.power_enabled
                ? "Power-source protection ENABLED."
                : "Power-source protection DISABLED.");
        if (previous_lid_enabled != guard.lid_enabled)
            log_message(LOG_NOTICE, guard.lid_enabled
                ? "Lid-close protection ENABLED."
                : "Lid-close protection DISABLED.");
        if (previous_grace != guard.grace_seconds)
            power_guard_log(LOG_NOTICE, "Grace period changed from %u to %u seconds.",
                   previous_grace, guard.grace_seconds);
        if (previous_port != guard.usb_port_selection)
            power_guard_log(LOG_NOTICE, "Monitored power input changed from %s to %s.",
                   previous_port == 0 ? "any supported external power source" : "a selected power connector",
                   guard.usb_port_selection == 0 ? "any supported external power source" : "a selected power connector");
    }
}

static void maintenance_tick(CFRunLoopTimerRef timer, void *context) {
    (void)timer; (void)context;
    if (stop_requested) {
        log_message(LOG_NOTICE, "Termination signal received; stopping protection engine.");
        CFRunLoopStop(CFRunLoopGetMain());
        return;
    }
    if (guard.power_enabled && guard.usb_port_selection != 0) update_selected_port();
    CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
    if (reload_requested || now >= guard.next_config_check) {
        if (reload_requested)
            log_message(LOG_NOTICE, "Explicit configuration reload requested.");
        reload_requested = 0;
        guard.next_config_check = now + 2.0;
        reload_configuration();
    }
}

int main(int argc, char **argv) {
    bool diagnostic_mode = false;
    if (argc == 2 && strcmp(argv[1], "--diagnostic") == 0) {
        diagnostic_mode = true;
    } else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--diagnostic]\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (geteuid() != 0) {
        log_message(LOG_ERR, "Protection engine must run as root; refusing to start.");
        return EXIT_FAILURE;
    }

    memset(&guard, 0, sizeof(guard));
    guard.diagnostic_mode = diagnostic_mode;
    guard.selected_port_state = -1;
    if (diagnostic_mode)
        log_message(LOG_NOTICE, "DIAGNOSTIC ONLY mode requested; shutdown execution is disabled.");
    reload_configuration();
    if (!install_signal_handlers()) {
        power_guard_log(LOG_ERR, "Could not install signal handlers: %s", strerror(errno));
        return EXIT_FAILURE;
    }

    CFRunLoopSourceRef source = IOPSNotificationCreateRunLoopSource(power_source_changed, NULL);
    if (source == NULL) {
        log_message(LOG_ERR, "Could not register power-source notifications.");
        return EXIT_FAILURE;
    }
    guard.power_source = source;
    CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);

    io_object_t notifier = IO_OBJECT_NULL;
    guard.root_port = IORegisterForSystemPower(
        NULL, &guard.power_notification_port, power_callback, &notifier);
    if (guard.root_port == IO_OBJECT_NULL || guard.power_notification_port == NULL) {
        log_message(LOG_ERR, "Could not register system power notifications.");
        CFRelease(source);
        return EXIT_FAILURE;
    }
    CFRunLoopSourceRef sleep_source =
        IONotificationPortGetRunLoopSource(guard.power_notification_port);
    if (sleep_source == NULL) {
        log_message(LOG_ERR, "Could not create sleep notification run-loop source.");
        IODeregisterForSystemPower(&notifier);
        IONotificationPortDestroy(guard.power_notification_port);
        IOServiceClose(guard.root_port);
        CFRelease(source);
        return EXIT_FAILURE;
    }
    CFRunLoopAddSource(CFRunLoopGetMain(), sleep_source, kCFRunLoopDefaultMode);

    guard.next_config_check = CFAbsoluteTimeGetCurrent() + 2.0;
    CFRunLoopTimerContext maintenance_context = {0, NULL, NULL, NULL, NULL};
    guard.maintenance_timer = CFRunLoopTimerCreate(
        kCFAllocatorDefault, CFAbsoluteTimeGetCurrent() + 0.5, 0.5, 0, 0,
        maintenance_tick, &maintenance_context);
    if (guard.maintenance_timer == NULL) {
        log_message(LOG_ERR, "Could not create maintenance timer; refusing to run without lifecycle/configuration monitoring.");
        IODeregisterForSystemPower(&notifier);
        IONotificationPortDestroy(guard.power_notification_port);
        IOServiceClose(guard.root_port);
        CFRelease(source);
        return EXIT_FAILURE;
    }
    CFRunLoopAddTimer(CFRunLoopGetMain(), guard.maintenance_timer, kCFRunLoopDefaultMode);

    if (!guard.diagnostic_mode) power_guard_xpc_start();
    power_guard_log(LOG_NOTICE, "Power Guard macOS protection engine started%s.",
           guard.diagnostic_mode ? " in DIAGNOSTIC ONLY mode" : "");
    const char *power_status = !guard.power_enabled ? "DISABLED" :
        (guard.armed ? "ARMED" :
         ((guard.usb_port_selection != 0 && guard.selected_port_state < 0) ||
          (guard.usb_port_selection == 0 &&
           strcmp(power_source_name(), "Unavailable") == 0)
              ? "WAITING FOR INITIAL DETECTION (not armed)"
              : "DISARMED (waiting for external power)"));
    power_guard_log(LOG_NOTICE,
        "Protection status at startup: power-source=%s; lid-close=%s.",
        power_status, guard.lid_enabled ? "ARMED" : "DISABLED");
    CFRunLoopRun();

    if (guard.maintenance_timer != NULL) {
        CFRunLoopTimerInvalidate(guard.maintenance_timer);
        CFRelease(guard.maintenance_timer);
        guard.maintenance_timer = NULL;
    }
    cancel_grace_period("Protection engine stopping; grace period cancelled.");
    if (guard.sleep_ack_timer != NULL) {
        CFRunLoopTimerInvalidate(guard.sleep_ack_timer);
        CFRelease(guard.sleep_ack_timer);
        guard.sleep_ack_timer = NULL;
    }
    if (guard.sleep_ack_pending) {
        log_message(LOG_WARNING, "Engine stopping with a pending sleep acknowledgement; acknowledging before teardown.");
        IOAllowPowerChange(guard.root_port, guard.sleep_notification_id);
        guard.sleep_ack_pending = false;
    }
    IODeregisterForSystemPower(&notifier);
    IONotificationPortDestroy(guard.power_notification_port);
    IOServiceClose(guard.root_port);
    CFRelease(source);
    return EXIT_SUCCESS;
}
