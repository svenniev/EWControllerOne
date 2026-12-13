#pragma once
#include "ew_app.h"
#include "ew_profiles.h"
typedef struct { ew_state_t sample; uint32_t last, next; bool initialized; } ew_activity_t;
void ew_activity_update(ew_activity_t *a, const ew_state_t *s, uint32_t now);
void ew_battery_colors(uint32_t rgb[8], uint32_t now, uint16_t mv, bool valid, bool usb, bool charging, bool usb_hid);
unsigned ew_ir_encode(const uint32_t *config, uint16_t pulses[68]);
uint8_t ew_motor_scaled(unsigned demand, unsigned cap);
void ew_oled_render(uint8_t pixels[1024], unsigned height, unsigned percent);
