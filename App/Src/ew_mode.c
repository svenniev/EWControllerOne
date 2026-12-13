#include "ew_mode.h"
#include "ew_profiles.h"
ew_mode_t ew_mode;
unsigned ew_profile_slot;
static uint16_t boot_buttons;
static char device_name[33];
static unsigned slot_for(uint16_t buttons) {
    return buttons&EW_BUTTON_Y ? 4 : buttons&EW_BUTTON_X ? 3 : buttons&EW_BUTTON_B ? 2 : buttons&EW_BUTTON_A ? 1 : 0;
}
ew_mode_t ew_mode_select(uint16_t buttons, bool ghost) {
    if (ghost || (buttons&EW_BUTTON_FUNCTION)) return EW_MODE_DIAGNOSTIC;
    const uint32_t *p=ew_profile(slot_for(buttons));
    if (!p[EP_TRANSPORT]) return EW_MODE_DIAGNOSTIC;
    if (p[EP_TRANSPORT]==1) return p[EP_DEVICES]&2 ? EW_MODE_BLE_COMBO : EW_MODE_BLE_GAMEPAD;
    return p[EP_DEVICES]&2 ? EW_MODE_USB_COMBO : EW_MODE_USB_GAMEPAD;
}
void ew_mode_latch(uint16_t buttons, bool ghost) {
    ew_profile_slot=slot_for(buttons); ew_mode=ew_mode_select(buttons,ghost);
    ew_profile_name(ew_profile(ew_profile_slot),device_name);
    boot_buttons=buttons&(EW_BUTTON_A|EW_BUTTON_B|EW_BUTTON_X|EW_BUTTON_Y|EW_BUTTON_FUNCTION);
}
uint16_t ew_mode_buttons(uint16_t buttons) {
    boot_buttons&=buttons; buttons&=(uint16_t)~boot_buttons;
    uint16_t consumed=0;
    if (buttons&EW_BUTTON_FUNCTION) for(unsigned i=0;i<2;++i) {
        uint16_t trigger=(uint16_t)(1u<<(i ? 7 : 3));
        if ((buttons&trigger) && ew_settings_live.word[EG_IR+i*EW_IR_WORDS+EI_PROTOCOL]) consumed|=trigger|EW_BUTTON_FUNCTION;
    }
    return buttons&~consumed;
}
bool ew_mode_ble(void) { return ew_mode<=EW_MODE_BLE_GAMEPAD; }
bool ew_mode_usb_hid(void) { return ew_mode==EW_MODE_USB_COMBO || ew_mode==EW_MODE_USB_GAMEPAD; }
uint8_t ew_mode_devices(void) { return ew_mode==EW_MODE_DIAGNOSTIC ? 0 : (uint8_t)ew_profile(ew_profile_slot)[EP_DEVICES]; }
bool ew_mode_mouse(void) { return (ew_mode_devices()&EW_DEVICE_MOUSE)!=0; }
const char *ew_mode_device_name(void) { return device_name; }
const char *ew_mode_name(void) {
    static const char *const names[]={"ble_combo","ble_gamepad","usb_combo","usb_gamepad","diagnostic"};
    return names[ew_mode];
}
