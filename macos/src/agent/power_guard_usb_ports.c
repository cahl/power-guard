#include "power_guard_usb_ports.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>

#define MAX_USB_PORT_CONTROLLERS 64

static CFArrayRef copy_port_controllers(void) {
    io_service_t battery = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("AppleSmartBattery"));
    if (battery == IO_OBJECT_NULL) return NULL;

    CFTypeRef value = IORegistryEntryCreateCFProperty(
        battery, CFSTR("PortControllerInfo"), kCFAllocatorDefault, 0);
    IOObjectRelease(battery);
    if (value == NULL || CFGetTypeID(value) != CFArrayGetTypeID()) {
        if (value != NULL) CFRelease(value);
        return NULL;
    }

    CFArrayRef controllers = (CFArrayRef)value;
    CFIndex count = CFArrayGetCount(controllers);
    if (count < 1 || count > MAX_USB_PORT_CONTROLLERS) {
        CFRelease(controllers);
        return NULL;
    }

    /* Reject malformed arrays as a whole; never guess at a partial mapping. */
    for (CFIndex i = 0; i < count; ++i) {
        CFTypeRef item = CFArrayGetValueAtIndex(controllers, i);
        if (item == NULL || CFGetTypeID(item) != CFDictionaryGetTypeID()) {
            CFRelease(controllers);
            return NULL;
        }
        CFTypeRef maximum = CFDictionaryGetValue(
            (CFDictionaryRef)item, CFSTR("PortControllerMaxPower"));
        if (maximum == NULL || CFGetTypeID(maximum) != CFNumberGetTypeID()) {
            CFRelease(controllers);
            return NULL;
        }
    }
    return controllers;
}

int power_guard_usb_port_count(void) {
    CFArrayRef controllers = copy_port_controllers();
    if (controllers == NULL) return -1;
    CFIndex count = CFArrayGetCount(controllers);
    CFRelease(controllers);
    return (int)count;
}

int power_guard_usb_port_powered(int selection) {
    if (selection < 1) return -1;
    CFArrayRef controllers = copy_port_controllers();
    if (controllers == NULL) return -1;

    CFIndex index = (CFIndex)(selection - 1);
    int result = -1;
    if (index < CFArrayGetCount(controllers)) {
        CFTypeRef item = CFArrayGetValueAtIndex(controllers, index);
        CFTypeRef maximum = CFDictionaryGetValue(
            (CFDictionaryRef)item, CFSTR("PortControllerMaxPower"));
        int milliwatts = 0;
        if (CFNumberGetValue((CFNumberRef)maximum, kCFNumberIntType, &milliwatts))
            result = milliwatts > 0 ? 1 : 0;
    }
    CFRelease(controllers);
    return result;
}
