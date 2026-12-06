/* Power Guard macOS power-source diagnostic.
 * Diagnostic only: never invokes shutdown or changes system power settings. */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/ps/IOPowerSources.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define DEFAULT_GRACE_SECONDS 15

typedef struct {
    CFRunLoopTimerRef timer;
    int grace_seconds;
    int armed;
    int on_ac;
} MonitorState;

static void log_message(const char *message) {
    time_t now = time(NULL);
    struct tm local_time;
    char timestamp[32];
    localtime_r(&now, &local_time);
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local_time);
    printf("[%s] %s\n", timestamp, message);
    fflush(stdout);
}

static const char *read_power_source(void) {
    CFTypeRef info = IOPSCopyPowerSourcesInfo();
    if (info == NULL) return "Unavailable";
    CFStringRef source = IOPSGetProvidingPowerSourceType(info);
    const char *result = "Unavailable";
    if (source != NULL && CFGetTypeID(source) == CFStringGetTypeID()) {
        /* IOPM*PowerKey constants are C strings, not CFStringRefs.
         * Wrap them with CFSTR before passing them to CFStringCompare. */
        if (CFStringCompare(source, CFSTR(kIOPMACPowerKey), 0) == kCFCompareEqualTo)
            result = "AC Power";
        else if (CFStringCompare(source, CFSTR(kIOPMBatteryPowerKey), 0) == kCFCompareEqualTo)
            result = "Battery Power";
        else if (CFStringCompare(source, CFSTR(kIOPMUPSPowerKey), 0) == kCFCompareEqualTo)
            result = "UPS Power";
    }
    CFRelease(info);
    return result;
}

static void grace_period_expired(CFRunLoopTimerRef timer, void *context) {
    (void)timer;
    MonitorState *state = (MonitorState *)context;
    if (!state->armed || state->on_ac) return;
    state->timer = NULL;
    state->armed = 0;
    CFRelease(timer);
    log_message("Grace period expired. WOULD SHUT DOWN (diagnostic only; no shutdown performed).");
}

static void cancel_grace_period(MonitorState *state) {
    if (state->timer != NULL) {
        CFRunLoopTimerInvalidate(state->timer);
        CFRelease(state->timer);
        state->timer = NULL;
        log_message("Grace period cancelled.");
    }
}

static void start_grace_period(MonitorState *state) {
    if (state->timer != NULL || !state->armed) return;
    CFRunLoopTimerContext context = {0, state, NULL, NULL, NULL};
    state->timer = CFRunLoopTimerCreate(
        kCFAllocatorDefault, CFAbsoluteTimeGetCurrent() + state->grace_seconds,
        0, 0, 0, grace_period_expired, &context);
    if (state->timer == NULL) {
        log_message("ERROR: Could not create grace-period timer.");
        return;
    }
    CFRunLoopAddTimer(CFRunLoopGetCurrent(), state->timer, kCFRunLoopDefaultMode);
    state->armed = 1;
    char message[160];
    snprintf(message, sizeof(message), "AC disconnected. Starting %d-second grace period.",
             state->grace_seconds);
    log_message(message);
}

static void power_source_changed(void *context) {
    MonitorState *state = (MonitorState *)context;
    const char *source = read_power_source();
    int now_on_ac = (source[0] == 'A' && source[1] == 'C');
    if (now_on_ac == state->on_ac) return;

    char message[160];
    snprintf(message, sizeof(message), "Power source changed: %s -> %s",
             state->on_ac ? "AC Power" : "Battery Power", source);
    log_message(message);
    state->on_ac = now_on_ac;

    if (state->on_ac) {
        state->armed = 1;
        cancel_grace_period(state);
    } else if (state->armed) {
        start_grace_period(state);
    }
}

int main(int argc, char **argv) {
    MonitorState state = {0};
    state.grace_seconds = DEFAULT_GRACE_SECONDS;
    if (argc == 2) {
        char *end = NULL;
        long value = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || value < 1 || value > 3600) {
            fprintf(stderr, "Usage: %s [grace-seconds: 1..3600]\n", argv[0]);
            return EXIT_FAILURE;
        }
        state.grace_seconds = (int)value;
    } else if (argc > 2) {
        fprintf(stderr, "Usage: %s [grace-seconds: 1..3600]\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *initial_source = read_power_source();
    state.on_ac = (initial_source[0] == 'A' && initial_source[1] == 'C');
    char message[160];
    snprintf(message, sizeof(message), "Initial power source: %s", initial_source);
    log_message(message);
    if (state.on_ac) {
        state.armed = 1;
        log_message("AC detected. Power-source monitoring armed.");
    } else {
        log_message("Started on battery/UPS. Monitoring is disarmed until AC is connected.");
    }

    CFRunLoopSourceRef notification_source =
        IOPSNotificationCreateRunLoopSource(power_source_changed, &state);
    if (notification_source == NULL) {
        log_message("ERROR: Could not register power-source notifications.");
        return EXIT_FAILURE;
    }
    CFRunLoopAddSource(CFRunLoopGetCurrent(), notification_source, kCFRunLoopDefaultMode);
    log_message("Monitoring started. Ctrl+C exits. No shutdown action is available.");
    CFRunLoopRun();
    cancel_grace_period(&state);
    CFRelease(notification_source);
    return EXIT_SUCCESS;
}
