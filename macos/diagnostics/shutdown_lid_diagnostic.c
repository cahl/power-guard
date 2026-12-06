/*
 * Power Guard macOS explicit clamshell-shutdown experiment.
 *
 * Separate, destructive diagnostic. Requires root and the exact
 * --test-shutdown argument. Only requests shutdown when a sleep callback
 * reports the clamshell closed. Not production code.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOMessage.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <spawn.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

typedef struct {
    io_connect_t root_port;
    CFRunLoopTimerRef acknowledgement_timer;
    intptr_t pending_notification_id;
    unsigned int delay_seconds;
    bool shutdown_requested;
    pid_t shutdown_pid;
} PowerState;

static void log_message(const char *message) {
    printf("[Power Guard] %s\n", message);
    fflush(stdout);
}

static bool inspect_clamshell_state(void) {
    io_service_t service = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("IOPMrootDomain"));
    if (service == IO_OBJECT_NULL) {
        log_message("Could not locate IOPMrootDomain; refusing shutdown.");
        return false;
    }

    CFTypeRef clamshell = IORegistryEntryCreateCFProperty(
        service, CFSTR("AppleClamshellState"), kCFAllocatorDefault, 0);
    CFTypeRef reason = IORegistryEntryCreateCFProperty(
        service, CFSTR("Last Sleep Reason"), kCFAllocatorDefault, 0);

    bool closed = false;
    if (clamshell != NULL && CFGetTypeID(clamshell) == CFBooleanGetTypeID()) {
        closed = CFBooleanGetValue(clamshell);
        log_message(closed
            ? "AppleClamshellState: YES (reported closed)"
            : "AppleClamshellState: NO (reported open)");
    } else {
        log_message("AppleClamshellState: unavailable; refusing shutdown.");
    }

    if (reason != NULL && CFGetTypeID(reason) == CFStringGetTypeID()) {
        char buffer[256];
        if (CFStringGetCString((CFStringRef)reason, buffer, sizeof(buffer),
                               kCFStringEncodingUTF8)) {
            printf("[Power Guard] Last Sleep Reason: %s\n", buffer);
            fflush(stdout);
        }
    }

    if (clamshell != NULL) CFRelease(clamshell);
    if (reason != NULL) CFRelease(reason);
    IOObjectRelease(service);
    return closed;
}

static bool request_shutdown(PowerState *state) {
    if (state->shutdown_requested) {
        log_message("Shutdown was already requested; not launching another.");
        return true;
    }

    pid_t child = 0;
    char *const arguments[] = { "/sbin/shutdown", "-h", "now", NULL };
    int result = posix_spawn(&child, arguments[0], NULL, NULL,
                             arguments, environ);
    if (result != 0) {
        fprintf(stderr, "[Power Guard] Could not launch shutdown: %s (%d).\n",
                strerror(result), result);
        fflush(stderr);
        return false;
    }

    state->shutdown_requested = true;
    state->shutdown_pid = child;
    printf("[Power Guard] Orderly shutdown command launched (PID %d).\n",
           (int)child);
    fflush(stdout);
    return true;
}

static void acknowledge_delayed_sleep(CFRunLoopTimerRef timer, void *context) {
    (void)timer;
    PowerState *state = (PowerState *)context;
    CFRunLoopTimerRef owned_timer = state->acknowledgement_timer;
    state->acknowledgement_timer = NULL;

    if (state->shutdown_pid > 0) {
        int status = 0;
        pid_t waited = waitpid(state->shutdown_pid, &status, WNOHANG);
        if (waited == state->shutdown_pid) {
            printf("[Power Guard] Shutdown command exited (status %d).\n",
                   WIFEXITED(status) ? WEXITSTATUS(status) : -1);
            fflush(stdout);
        } else if (waited == 0) {
            log_message("Shutdown command is still running.");
        } else if (waited < 0 && errno != ECHILD) {
            perror("[Power Guard] waitpid");
        }
        state->shutdown_pid = 0;
    }

    log_message("Acknowledging pending sleep transition.");
    IOReturn result = IOAllowPowerChange(
        state->root_port, state->pending_notification_id);
    printf("[Power Guard] IOAllowPowerChange result: 0x%x\n", result);
    fflush(stdout);

    if (owned_timer != NULL) {
        CFRunLoopTimerInvalidate(owned_timer);
        CFRelease(owned_timer);
    }
}

static void schedule_acknowledgement(PowerState *state,
                                     intptr_t notification_id) {
    state->pending_notification_id = notification_id;
    CFRunLoopTimerContext context = { 0, state, NULL, NULL, NULL };
    state->acknowledgement_timer = CFRunLoopTimerCreate(
        kCFAllocatorDefault,
        CFAbsoluteTimeGetCurrent() + state->delay_seconds,
        0, 0, 0, acknowledge_delayed_sleep, &context);

    if (state->acknowledgement_timer == NULL) {
        log_message("Could not create acknowledgement timer; acknowledging immediately.");
        IOAllowPowerChange(state->root_port, notification_id);
        return;
    }
    CFRunLoopAddTimer(CFRunLoopGetCurrent(), state->acknowledgement_timer,
                      kCFRunLoopDefaultMode);
}

static void power_callback(void *refcon, io_service_t service,
                           natural_t message_type, void *message_argument) {
    (void)service;
    PowerState *state = (PowerState *)refcon;

    switch (message_type) {
    case kIOMessageCanSystemSleep:
        IOAllowPowerChange(state->root_port, (intptr_t)message_argument);
        break;

    case kIOMessageSystemWillSleep: {
        log_message("SystemWillSleep received.");
        bool lid_closed = inspect_clamshell_state();

        if (lid_closed) {
            log_message("Physical clamshell closure detected; requesting orderly shutdown.");
            if (!request_shutdown(state))
                log_message("Shutdown request failed; normal sleep will continue.");
        } else {
            log_message("Clamshell is not reported closed; no shutdown requested.");
        }

        if (state->acknowledgement_timer != NULL) {
            log_message("An acknowledgement is already pending; acknowledging this event immediately.");
            IOAllowPowerChange(state->root_port, (intptr_t)message_argument);
        } else {
            printf("[Power Guard] Waiting %u seconds before acknowledging sleep.\n",
                   state->delay_seconds);
            fflush(stdout);
            schedule_acknowledgement(state, (intptr_t)message_argument);
        }
        break;
    }

    case kIOMessageSystemWillPowerOn:
        log_message("SystemWillPowerOn received.");
        break;
    case kIOMessageSystemHasPoweredOn:
        log_message("SystemHasPoweredOn received.");
        break;
    case kIOMessageSystemWillNotSleep:
        log_message("SystemWillNotSleep received.");
        break;
    default:
        break;
    }
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3 || strcmp(argv[1], "--test-shutdown") != 0) {
        fprintf(stderr,
            "This diagnostic can power off the Mac.\n"
            "Usage: sudo %s --test-shutdown [acknowledgement-delay: 1..20]\n",
            argv[0]);
        return 2;
    }
    if (geteuid() != 0) {
        fprintf(stderr, "Run this explicitly enabled test with sudo (root required).\n");
        return 1;
    }

    PowerState state = {0};
    state.delay_seconds = 15;
    if (argc == 3) {
        char *end = NULL;
        errno = 0;
        long value = strtol(argv[2], &end, 10);
        if (errno != 0 || end == argv[2] || *end != '\0' ||
            value < 1 || value > 20) {
            fprintf(stderr, "Acknowledgement delay must be an integer from 1 to 20 seconds.\n");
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
    log_message("EXPLICIT SHUTDOWN TEST MODE ENABLED.");
    log_message("A physical lid-close notification will launch /sbin/shutdown -h now.");
    log_message("Do not run unless you are ready for this Mac to power off.");
    printf("[Power Guard] Sleep acknowledgement delay: %u seconds.\n",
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
