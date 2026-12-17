#ifndef POWER_GUARD_USB_PORTS_H
#define POWER_GUARD_USB_PORTS_H
#include <stddef.h>
/* Returns mapped physical connectors or legacy generic USB-C controllers, or -1 if unavailable. */
int power_guard_usb_port_count(void);
/* selection is one-based; writes a connector/controller label or returns -1. */
int power_guard_usb_port_label(int selection, char *buffer, size_t buffer_size);
/* selection is one-based; returns 1 powered, 0 not powered, -1 unknown. */
int power_guard_usb_port_powered(int selection);
#endif
