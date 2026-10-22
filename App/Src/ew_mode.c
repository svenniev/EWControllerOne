#include "ew_mode.h"
ew_mode_t ew_mode;
static uint16_t boot_buttons;
ew_mode_t ew_mode_select(uint16_t buttons, bool ghost) {
    if (ghost) return EW_MODE_DIAGNOSTIC;
    /* Deterministic recovery priority for multiple selectors: Y, X, B, A. */
    if (buttons&EW_BUTTON_Y) return EW_MODE_DIAGNOSTIC;
    if (buttons&EW_BUTTON_X) return EW_MODE_USB_GAMEPAD;
    if (buttons&EW_BUTTON_B) return EW_MODE_USB_COMBO;
    if (buttons&EW_BUTTON_A) return EW_MODE_BLE_GAMEPAD;
    return EW_MODE_BLE_COMBO;
}
void ew_mode_latch(uint16_t buttons, bool ghost) {
    ew_mode=ew_mode_select(buttons,ghost);
    boot_buttons=buttons&(EW_BUTTON_A|EW_BUTTON_B|EW_BUTTON_X|EW_BUTTON_Y);
}
uint16_t ew_mode_buttons(uint16_t buttons) {
    boot_buttons&=buttons; /* Release each selector before sending it as input. */
    return buttons&~boot_buttons;
}
bool ew_mode_ble(void) { return ew_mode<=EW_MODE_BLE_GAMEPAD; }
bool ew_mode_usb_hid(void) { return ew_mode==EW_MODE_USB_COMBO || ew_mode==EW_MODE_USB_GAMEPAD; }
bool ew_mode_mouse(void) { return ew_mode==EW_MODE_BLE_COMBO || ew_mode==EW_MODE_USB_COMBO; }
const char *ew_mode_name(void) {
    static const char *const names[]={"ble_combo","ble_gamepad","usb_combo","usb_gamepad","diagnostic"};
    return names[ew_mode];
}
