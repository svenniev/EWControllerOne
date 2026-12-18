#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef enum {
    EW_MODE_BLE_COMBO, EW_MODE_BLE_GAMEPAD, EW_MODE_USB_COMBO,
    EW_MODE_USB_GAMEPAD, EW_MODE_DIAGNOSTIC
} ew_mode_t;
#define EW_BUTTON_FUNCTION (1u<<10)
#define EW_BUTTON_UP (1u<<0)
#define EW_BUTTON_DOWN (1u<<8)
#define EW_BUTTON_A (1u<<1)
#define EW_BUTTON_B (1u<<5)
#define EW_BUTTON_X (1u<<9)
#define EW_BUTTON_Y (1u<<13)
extern ew_mode_t ew_mode;
ew_mode_t ew_mode_select(uint16_t buttons, bool ghost);
bool ew_mode_ble(void);
bool ew_mode_usb_hid(void);
bool ew_mode_mouse(void);
const char *ew_mode_name(void);
void ew_mode_latch(uint16_t buttons, bool ghost);
uint16_t ew_mode_buttons(uint16_t buttons);

extern unsigned ew_profile_slot;
uint8_t ew_mode_devices(void);
const char *ew_mode_device_name(void);
