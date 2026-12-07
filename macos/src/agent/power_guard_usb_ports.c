#include "power_guard_usb_ports.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>

/*
 * AppleSmartBattery's PortControllerInfo is an undocumented IOKit property.
 * Selection values: 1..4 correspond to controller indices 0..3.
 * Return -1 when the registry data is unavailable or malformed.
 */
int power_guard_usb_port_powered(int selection) {
    if (selection < 1 || selection > 4) return -1;
    io_service_t battery = IOServiceGetMatchingService(
        kIOMainPortDefault, IOServiceMatching("AppleSmartBattery"));
    if (battery == IO_OBJECT_NULL) return -1;

    CFTypeRef value = IORegistryEntryCreateCFProperty(
        battery, CFSTR("PortControllerInfo"), kCFAllocatorDefault, 0);
    IOObjectRelease(battery);
    if (value == NULL || CFGetTypeID(value) != CFArrayGetTypeID()) {
        if (value != NULL) CFRelease(value);
        return -1;
    }

    CFArrayRef controllers = (CFArrayRef)value;
    CFIndex index = (CFIndex)(selection - 1);
    int result = -1;
    if (CFArrayGetCount(controllers) > index) {
        CFTypeRef item = CFArrayGetValueAtIndex(controllers, index);
        if (item != NULL && CFGetTypeID(item) == CFDictionaryGetTypeID()) {
            CFTypeRef maximum = CFDictionaryGetValue(
                (CFDictionaryRef)item, CFSTR("PortControllerMaxPower"));
            if (maximum != NULL && CFGetTypeID(maximum) == CFNumberGetTypeID()) {
                int milliwatts = 0;
                if (CFNumberGetValue((CFNumberRef)maximum, kCFNumberIntType, &milliwatts))
                    result = milliwatts > 0 ? 1 : 0;
            }
        }
    }
    CFRelease(value);
    return result;
}
