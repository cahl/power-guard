#ifndef POWER_GUARD_USB_PORTS_H
#define POWER_GUARD_USB_PORTS_H
/* Returns the number of usable controller entries, or -1 if unavailable/invalid. */
int power_guard_usb_port_count(void);
/* selection is a one-based controller index; returns 1 powered, 0 not powered, -1 unknown. */
int power_guard_usb_port_powered(int selection);
#endif
