#ifndef POWER_GUARD_USB_PORTS_H
#define POWER_GUARD_USB_PORTS_H
/* selection 1..4; returns 1 powered, 0 not powered, -1 unknown */
int power_guard_usb_port_powered(int selection);
#endif
