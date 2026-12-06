/* Power Guard macOS sleep/lid diagnostic.
 * Diagnostic only: acknowledges sleep normally; never delays or shuts down.
 * AppleClamshellState and Last Sleep Reason are undocumented properties. */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOMessage.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <stdint.h>
#include <stdio.h>

typedef struct { io_connect_t root_port; } PowerState;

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

static void power_callback(void *refcon, io_service_t service,
                           natural_t message_type, void *message_argument) {
    (void)service;
    PowerState *state = (PowerState *)refcon;
    switch (message_type) {
    case kIOMessageCanSystemSleep:
        log_message("CanSystemSleep received; allowing sleep.");
        IOAllowPowerChange(state->root_port, (intptr_t)message_argument);
        break;
    case kIOMessageSystemWillSleep:
        log_message("SystemWillSleep received.");
        inspect_clamshell_state();
        log_message("Acknowledging sleep immediately; no delay or shutdown.");
        IOAllowPowerChange(state->root_port, (intptr_t)message_argument);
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

int main(void) {
    PowerState state = {0};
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
    log_message("No sleep prevention, delay, or shutdown action enabled.");
    CFRunLoopRun();
    IODeregisterForSystemPower(&notifier);
    IONotificationPortDestroy(notification_port);
    IOServiceClose(state.root_port);
    return 0;
}
