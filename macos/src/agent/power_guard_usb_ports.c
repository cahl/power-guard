#include "power_guard_usb_ports.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_USB_PORT_CONTROLLERS 64
#define CONNECTOR_LABEL_SIZE 64

typedef struct {
    int primary_port;
    char label[CONNECTOR_LABEL_SIZE];
} PowerGuardConnector;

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

static int compare_connectors(const void *left, const void *right) {
    const PowerGuardConnector *a = left;
    const PowerGuardConnector *b = right;
    return (a->primary_port > b->primary_port) - (a->primary_port < b->primary_port);
}

static int append_connector_services(const char *service_class,
                                     const char *expected_type,
                                     PowerGuardConnector *connectors,
                                     size_t *count) {
    CFMutableDictionaryRef matching = IOServiceMatching(service_class);
    if (matching == NULL) return -1;

    io_iterator_t iterator = IO_OBJECT_NULL;
    kern_return_t status = IOServiceGetMatchingServices(
        kIOMainPortDefault, matching, &iterator);
    if (status != KERN_SUCCESS) return -1;

    int result = 0;
    io_service_t service = IO_OBJECT_NULL;
    while ((service = IOIteratorNext(iterator)) != IO_OBJECT_NULL) {
        CFTypeRef type_value = IORegistryEntryCreateCFProperty(
            service, CFSTR("PortTypeDescription"), kCFAllocatorDefault, 0);
        CFTypeRef primary_value = IORegistryEntryCreateCFProperty(
            service, CFSTR("IOAccessoryPrimaryDevicePort"), kCFAllocatorDefault, 0);
        io_name_t service_name = {0};
        int primary_port = 0;
        char type_name[64] = {0};

        bool valid = type_value != NULL &&
            CFGetTypeID(type_value) == CFStringGetTypeID() &&
            CFStringGetCString((CFStringRef)type_value, type_name,
                               sizeof(type_name), kCFStringEncodingUTF8) &&
            strcmp(type_name, expected_type) == 0 &&
            primary_value != NULL &&
            CFGetTypeID(primary_value) == CFNumberGetTypeID() &&
            CFNumberGetValue((CFNumberRef)primary_value,
                             kCFNumberIntType, &primary_port) &&
            IORegistryEntryGetName(service, service_name) == KERN_SUCCESS;

        if (type_value != NULL) CFRelease(type_value);
        if (primary_value != NULL) CFRelease(primary_value);

        if (!valid || *count >= MAX_USB_PORT_CONTROLLERS) {
            result = -1;
            IOObjectRelease(service);
            break;
        }

        PowerGuardConnector connector = {0};
        connector.primary_port = primary_port;
        if (strcmp(expected_type, "MagSafe 3") == 0) {
            (void)snprintf(connector.label, sizeof(connector.label), "MagSafe 3");
        } else {
            const char *at = strrchr(service_name, '@');
            char *end = NULL;
            long port_number = at == NULL ? 0 : strtol(at + 1, &end, 10);
            if (at == NULL || end == at + 1 || *end != '\0' ||
                port_number < 1 || port_number > 99) {
                result = -1;
                IOObjectRelease(service);
                break;
            }
            (void)snprintf(connector.label, sizeof(connector.label),
                           "USB-C port %ld", port_number);
        }
        connectors[(*count)++] = connector;
        IOObjectRelease(service);
    }

    IOObjectRelease(iterator);
    return result;
}

/*
 * Apple does not publish a controller identifier inside each
 * AppleSmartBattery PortControllerInfo dictionary. On supported hardware,
 * the array is ordered by the corresponding connector's
 * IOAccessoryPrimaryDevicePort value. We enumerate both USB-C and MagSafe 3
 * AppleHPM services, sort by that value, and only expose per-connector
 * monitoring when the service and controller counts agree and identifiers
 * are unique. This is observed behaviour, not a documented Apple contract.
 */
static int copy_connector_map(PowerGuardConnector *connectors,
                              CFArrayRef *controllers_out) {
    CFArrayRef controllers = copy_port_controllers();
    if (controllers == NULL) return -1;

    size_t connector_count = 0;
    int status = append_connector_services(
        "AppleHPMInterfaceType10", "USB-C", connectors, &connector_count);
    if (status == 0) {
        status = append_connector_services(
            "AppleHPMInterfaceType11", "MagSafe 3", connectors, &connector_count);
    }

    CFIndex controller_count = CFArrayGetCount(controllers);
    if (status != 0 || connector_count == 0 ||
        connector_count != (size_t)controller_count) {
        CFRelease(controllers);
        return -1;
    }

    qsort(connectors, connector_count, sizeof(connectors[0]), compare_connectors);
    for (size_t i = 1; i < connector_count; ++i) {
        if (connectors[i - 1].primary_port == connectors[i].primary_port) {
            CFRelease(controllers);
            return -1;
        }
    }

    *controllers_out = controllers;
    return (int)connector_count;
}

int power_guard_usb_port_count(void) {
    PowerGuardConnector connectors[MAX_USB_PORT_CONTROLLERS];
    CFArrayRef controllers = NULL;
    int count = copy_connector_map(connectors, &controllers);
    if (controllers != NULL) CFRelease(controllers);
    return count;
}

int power_guard_usb_port_label(int selection, char *buffer, size_t buffer_size) {
    if (selection < 1 || buffer == NULL || buffer_size == 0) return -1;

    PowerGuardConnector connectors[MAX_USB_PORT_CONTROLLERS];
    CFArrayRef controllers = NULL;
    int count = copy_connector_map(connectors, &controllers);
    if (count < 0 || selection > count) {
        if (controllers != NULL) CFRelease(controllers);
        return -1;
    }

    (void)snprintf(buffer, buffer_size, "%s", connectors[selection - 1].label);
    CFRelease(controllers);
    return 0;
}

int power_guard_usb_port_powered(int selection) {
    if (selection < 1) return -1;

    PowerGuardConnector connectors[MAX_USB_PORT_CONTROLLERS];
    CFArrayRef controllers = NULL;
    int count = copy_connector_map(connectors, &controllers);
    if (count < 0 || selection > count) {
        if (controllers != NULL) CFRelease(controllers);
        return -1;
    }

    CFTypeRef item = CFArrayGetValueAtIndex(controllers, (CFIndex)(selection - 1));
    CFTypeRef maximum = CFDictionaryGetValue(
        (CFDictionaryRef)item, CFSTR("PortControllerMaxPower"));
    int milliwatts = 0;
    int result = CFNumberGetValue((CFNumberRef)maximum, kCFNumberIntType, &milliwatts)
        ? (milliwatts > 0 ? 1 : 0) : -1;
    CFRelease(controllers);
    return result;
}
