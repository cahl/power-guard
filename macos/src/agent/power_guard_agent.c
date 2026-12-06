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
#include <unistd.h>

extern char **environ;

#define PREF_DOMAIN CFSTR("cloud.eth0.powerguard")
#define DEFAULT_GRACE_SECONDS 15
#define SLEEP_ACK_DELAY_SECONDS 10

typedef struct {
    io_connect_t root_port;
    IONotificationPortRef power_notification_port;
    CFRunLoopSourceRef power_source;
    CFRunLoopTimerRef grace_timer;
    CFRunLoopTimerRef sleep_ack_timer;
    intptr_t sleep_notification_id;
    bool power_enabled;
    bool lid_enabled;
    bool armed;
    bool on_ac;
    bool shutdown_started;
    bool diagnostic_mode;
    unsigned int grace_seconds;
} Guard;

static Guard guard;

static void log_message(int priority, const char *message) {
    syslog(priority, "%s", message);
}

static bool read_boolean(CFStringRef key, bool fallback) {
    CFPropertyListRef value = CFPreferencesCopyValue(key, PREF_DOMAIN, kCFPreferencesAnyUser, kCFPreferencesAnyHost);
    bool result = fallback;
    if (value != NULL && CFGetTypeID(value) == CFBooleanGetTypeID())
        result = CFBooleanGetValue((CFBooleanRef)value);
    if (value != NULL) CFRelease(value);
    return result;
}

static unsigned int read_grace_seconds(void) {
    CFPropertyListRef value = CFPreferencesCopyValue(CFSTR("GracePeriodSeconds"), PREF_DOMAIN, kCFPreferencesAnyUser, kCFPreferencesAnyHost);
    long seconds = DEFAULT_GRACE_SECONDS;
    if (value != NULL && CFGetTypeID(value) == CFNumberGetTypeID())
        CFNumberGetValue((CFNumberRef)value, kCFNumberLongType, &seconds);
    if (value != NULL) CFRelease(value);
    if (seconds < 1) seconds = 1;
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
        syslog(LOG_NOTICE, "DIAGNOSTIC ONLY: shutdown request blocked: %s", reason);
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
        syslog(LOG_ERR, "Could not launch orderly shutdown: %s", strerror(result));
        return;
    }
    syslog(LOG_NOTICE, "Orderly shutdown command launched (pid %d)", (int)child);
}

static void cancel_grace_period(const char *reason) {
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
    if (owned != NULL) CFRelease(owned);
    if (guard.power_enabled && guard.armed && !guard.on_ac)
        request_orderly_shutdown("AC power grace period expired; requesting shutdown.");
}

static void start_grace_period(void) {
    if (!guard.power_enabled || !guard.armed || guard.on_ac || guard.grace_timer != NULL)
        return;
    syslog(LOG_WARNING, "AC disconnected; starting %u-second grace period", guard.grace_seconds);
    guard.grace_timer = CFRunLoopTimerCreate(
        kCFAllocatorDefault, CFAbsoluteTimeGetCurrent() + guard.grace_seconds,
        0, 0, 0, grace_period_expired, NULL);
    if (guard.grace_timer == NULL) {
        if (guard.diagnostic_mode)
            log_message(LOG_ERR, "DIAGNOSTIC ONLY: could not create grace timer; no action taken.");
        else
            request_orderly_shutdown("Could not create grace timer; failing safe with shutdown.");
        return;
    }
    CFRunLoopAddTimer(CFRunLoopGetCurrent(), guard.grace_timer, kCFRunLoopDefaultMode);
}

static void power_source_changed(void *context) {
    (void)context;
    const char *source = power_source_name();
    bool now_ac = strcmp(source, "AC Power") == 0;
    syslog(LOG_NOTICE, "Power source changed: %s", source);
    if (now_ac) {
        guard.on_ac = true;
        guard.armed = true;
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
    syslog(result == kIOReturnSuccess ? LOG_NOTICE : LOG_ERR,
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
            guard.sleep_notification_id = (intptr_t)message_argument;
            if (guard.sleep_ack_timer == NULL) {
                CFRunLoopTimerContext context = {0, NULL, NULL, NULL, NULL};
                guard.sleep_ack_timer = CFRunLoopTimerCreate(
                    kCFAllocatorDefault,
                    CFAbsoluteTimeGetCurrent() + SLEEP_ACK_DELAY_SECONDS,
                    0, 0, 0, acknowledge_sleep, &context);
                if (guard.sleep_ack_timer != NULL)
                    CFRunLoopAddTimer(CFRunLoopGetCurrent(), guard.sleep_ack_timer,
                                      kCFRunLoopDefaultMode);
                else
                    IOAllowPowerChange(guard.root_port, guard.sleep_notification_id);
            } else {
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
    bool was_power_enabled = guard.power_enabled;
    guard.power_enabled = read_boolean(CFSTR("PowerProtectionEnabled"), false);
    guard.lid_enabled = read_boolean(CFSTR("LidProtectionEnabled"), false);
    guard.grace_seconds = read_grace_seconds();
    if (guard.diagnostic_mode) {
        /* Observe both event streams regardless of stored preferences. */
        guard.power_enabled = true;
        guard.lid_enabled = true;
        log_message(LOG_NOTICE, "DIAGNOSTIC ONLY: monitoring enabled; all shutdown actions are blocked.");
    }

    if (!guard.power_enabled) {
        guard.armed = false;
        cancel_grace_period("Power-source protection disabled.");
    } else if (!was_power_enabled) {
        const char *source = power_source_name();
        guard.on_ac = strcmp(source, "AC Power") == 0;
        guard.armed = guard.on_ac;
        syslog(LOG_NOTICE, "Power-source protection enabled; initial source: %s", source);
    }
    syslog(LOG_NOTICE, "Configuration loaded: power=%s lid=%s grace=%us",
           guard.power_enabled ? "enabled" : "disabled",
           guard.lid_enabled ? "enabled" : "disabled", guard.grace_seconds);
}

int main(int argc, char **argv) {
    bool diagnostic_mode = false;
    if (argc == 2 && strcmp(argv[1], "--diagnostic") == 0) {
        diagnostic_mode = true;
    } else if (argc != 1) {
        fprintf(stderr, "Usage: %s [--diagnostic]\n", argv[0]);
        return EXIT_FAILURE;
    }

    openlog("PowerGuard", LOG_PID | LOG_NDELAY, LOG_DAEMON);
    if (geteuid() != 0) {
        log_message(LOG_ERR, "Protection engine must run as root; refusing to start.");
        return EXIT_FAILURE;
    }

    memset(&guard, 0, sizeof(guard));
    guard.diagnostic_mode = diagnostic_mode;
    if (diagnostic_mode)
        log_message(LOG_NOTICE, "DIAGNOSTIC ONLY mode requested; shutdown execution is disabled.");
    reload_configuration();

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

    syslog(LOG_NOTICE, "Power Guard macOS protection engine started%s.",
           guard.diagnostic_mode ? " in DIAGNOSTIC ONLY mode" : "");
    CFRunLoopRun();

    cancel_grace_period("Protection engine stopping; grace period cancelled.");
    if (guard.sleep_ack_timer != NULL) {
        CFRunLoopTimerInvalidate(guard.sleep_ack_timer);
        CFRelease(guard.sleep_ack_timer);
    }
    IODeregisterForSystemPower(&notifier);
    IONotificationPortDestroy(guard.power_notification_port);
    IOServiceClose(guard.root_port);
    CFRelease(source);
    closelog();
    return EXIT_SUCCESS;
}
