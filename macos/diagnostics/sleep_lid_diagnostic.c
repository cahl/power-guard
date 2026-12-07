/* Power Guard macOS sleep/lid diagnostic.
 * Diagnostic only: optionally delays sleep acknowledgement, never shuts down.
 * AppleClamshellState and Last Sleep Reason are undocumented properties. */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOMessage.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    io_connect_t root_port;
    CFRunLoopTimerRef acknowledgement_timer;
    intptr_t pending_notification_id;
    unsigned int delay_seconds;
} PowerState;

static void log_message(const char *message) {
    printf("[Power Guard] %s\n", message);
    fflush(stdout);
}

static void inspect_clamshell_state(void) {
    io_service_t service = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("IOPMrootDomain"));
    if (service == IO_OBJECT_NULL) {
        log_message("Could not locate IOPMrootDomain.");
        return;
    }
    CFTypeRef clamshell = IORegistryEntryCreateCFProperty(
        service, CFSTR("AppleClamshellState"), kCFAllocatorDefault, 0);
    CFTypeRef reason = IORegistryEntryCreateCFProperty(
        service, CFSTR("Last Sleep Reason"), kCFAllocatorDefault, 0);
    if (clamshell != NULL && CFGetTypeID(clamshell) == CFBooleanGetTypeID()) {
        log_message(CFBooleanGetValue(clamshell)
            ? "AppleClamshellState: YES (reported closed)"
            : "AppleClamshellState: NO (reported open)");
    } else log_message("AppleClamshellState: unavailable.");

    if (reason != NULL && CFGetTypeID(reason) == CFStringGetTypeID()) {
        char buffer[256];
        if (CFStringGetCString((CFStringRef)reason, buffer, sizeof(buffer),
                               kCFStringEncodingUTF8)) {
            printf("[Power Guard] Last Sleep Reason: %s\n", buffer);
            fflush(stdout);
        }
    } else log_message("Last Sleep Reason: unavailable.");

    if (clamshell != NULL) CFRelease(clamshell);
    if (reason != NULL) CFRelease(reason);
    IOObjectRelease(service);
}

static void acknowledge_delayed_sleep(CFRunLoopTimerRef timer, void *context) {
    (void)timer;
    PowerState *state = (PowerState *)context;
    CFRunLoopTimerRef owned_timer = state->acknowledgement_timer;
    state->acknowledgement_timer = NULL;
    log_message("Delay elapsed; acknowledging the pending sleep transition.");
    IOReturn result = IOAllowPowerChange(
        state->root_port, state->pending_notification_id);
    printf("[Power Guard] IOAllowPowerChange result: 0x%x\n", result);
    fflush(stdout);
    if (owned_timer != NULL) {
        CFRunLoopTimerInvalidate(owned_timer);
        CFRelease(owned_timer);
    }
}

static void power_callback(void *refcon, io_service_t service,
                           natural_t message_type, void *message_argument) {
    (void)service;
    PowerState *state = (PowerState *)refcon;
    switch (message_type) {
    case kIOMessageCanSystemSleep:
        log_message("CanSystemSleep received; allowing idle sleep.");
        IOAllowPowerChange(state->root_port, (intptr_t)message_argument);
        break;
    case kIOMessageSystemWillSleep:
        log_message("SystemWillSleep received.");
        inspect_clamshell_state();
        if (state->delay_seconds == 0) {
            log_message("Acknowledging sleep immediately; no delay or shutdown.");
            IOAllowPowerChange(state->root_port, (intptr_t)message_argument);
        } else if (state->acknowledgement_timer != NULL) {
            log_message("A sleep acknowledgement is already pending; acknowledging this event immediately.");
            IOAllowPowerChange(state->root_port, (intptr_t)message_argument);
        } else {
            state->pending_notification_id = (intptr_t)message_argument;
            printf("[Power Guard] Delaying acknowledgement by %u seconds (diagnostic only).\n",
                   state->delay_seconds);
            fflush(stdout);
            CFRunLoopTimerContext timer_context = {
                0, state, NULL, NULL, NULL
            };
            state->acknowledgement_timer = CFRunLoopTimerCreate(
                kCFAllocatorDefault,
                CFAbsoluteTimeGetCurrent() + state->delay_seconds,
                0, 0, 0, acknowledge_delayed_sleep, &timer_context);
            if (state->acknowledgement_timer == NULL) {
                log_message("Could not create delay timer; acknowledging immediately.");
                IOAllowPowerChange(state->root_port, state->pending_notification_id);
            } else {
                CFRunLoopAddTimer(CFRunLoopGetCurrent(),
                                  state->acknowledgement_timer,
                                  kCFRunLoopDefaultMode);
            }
        }
        break;
    case kIOMessageSystemWillPowerOn: log_message("SystemWillPowerOn received."); break;
    case kIOMessageSystemHasPoweredOn: log_message("SystemHasPoweredOn received."); break;
    case kIOMessageSystemWillNotSleep: log_message("SystemWillNotSleep received."); break;
    default:
        printf("[Power Guard] Unknown power notification: 0x%x\n", message_type);
        fflush(stdout);
        break;
    }
}

int main(int argc, char **argv) {
    PowerState state = {0};
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [acknowledgement-delay-seconds: 0..20]\n", argv[0]);
        return 2;
    }
    if (argc == 2) {
        char *end = NULL;
        errno = 0;
        long value = strtol(argv[1], &end, 10);
        if (errno != 0 || end == argv[1] || *end != '\0' ||
            value < 0 || value > 20) {
            fprintf(stderr, "Delay must be an integer from 0 to 20 seconds.\n");
            return 2;
        }
        state.delay_seconds = (unsigned int)value;
    }

    IONotificationPortRef notification_port = NULL;
    io_object_t notifier = IO_OBJECT_NULL;
    state.root_port = IORegisterForSystemPower(
        &state, &notification_port, power_callback, &notifier);
    if (state.root_port == IO_OBJECT_NULL || notification_port == NULL) {
        fprintf(stderr, "Failed to register for system power notifications.\n");
        return 1;
    }
    CFRunLoopSourceRef source = IONotificationPortGetRunLoopSource(notification_port);
    if (source == NULL) {
        fprintf(stderr, "Failed to obtain notification run-loop source.\n");
        IODeregisterForSystemPower(&notifier);
        IONotificationPortDestroy(notification_port);
        IOServiceClose(state.root_port);
        return 1;
    }
    CFRunLoopAddSource(CFRunLoopGetCurrent(), source, kCFRunLoopDefaultMode);
    log_message("Sleep/lid diagnostic started.");
    log_message("No sleep prevention or shutdown action is enabled.");
    printf("[Power Guard] Acknowledgement delay: %u seconds.\n",
           state.delay_seconds);
    fflush(stdout);
    CFRunLoopRun();
    if (state.acknowledgement_timer != NULL) {
        CFRunLoopTimerInvalidate(state.acknowledgement_timer);
        CFRelease(state.acknowledgement_timer);
    }
    IODeregisterForSystemPower(&notifier);
    IONotificationPortDestroy(notification_port);
    IOServiceClose(state.root_port);
    return 0;
}
