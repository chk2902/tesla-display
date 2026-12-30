#pragma once
// Tasten an der Gehäusekante. buttons_start() einmal nach bsp_display_start() aufrufen (braucht
// den I2C-Bus des Board-Pakets); buttons_take() liefert den letzten Druck (BUTTON_*) oder -1.

#ifdef __cplusplus
extern "C" {
#endif

enum { BUTTON_KEY3 = 0, BUTTON_BOOT = 1, BUTTON_PWR = 2, BUTTON_COUNT = 3 };

void buttons_start(void);
int buttons_take(void);

#ifdef __cplusplus
}
#endif
