#pragma once
#include "ew_hid.h"
#include "ew_profiles.h"
#define EW_KEYBOARD_SIZE 8
#define EW_KEY_BITMAP_SIZE 29
#define EW_HID_MAX_SIZE EW_GAMEPAD_SIZE
extern const uint8_t ew_hid_keyboard_map[];
extern const uint16_t ew_hid_keyboard_map_size;
const uint8_t *ew_hid_profile_descriptor(uint8_t devices, uint16_t *size);
typedef struct {
    ew_hid_motion_t mouse, raw, gyro;
    int64_t mouse_fraction[2], wheel_fraction, velocity[2];
    int32_t stick[2]; /* thousandths of HID stick units */
    uint32_t previous, pulse_until[EW_ACTION_COUNT], pulse_mask;
    uint8_t pulse_ack[EW_ACTION_COUNT];
    bool pressure, clock, gesture_armed;
    uint32_t velocity_at, key_phase, at, sample_at, gesture_at, gesture_last, gesture_until;
    uint8_t gesture_candidate;
    int32_t key_accumulator[2];
    uint8_t joy_taps; /* left, right, up, down */
    uint8_t gamepad[EW_GAMEPAD_SIZE], keyboard[EW_KEY_BITMAP_SIZE], mouse_buttons;
} ew_profile_hid_t;
void ew_profile_hid_reset(ew_profile_hid_t *r);
void ew_profile_hid_update(ew_profile_hid_t *r, const ew_state_t *s, uint32_t now);
unsigned ew_profile_hid_report(const ew_profile_hid_t *r, unsigned id, uint8_t *out);
void ew_profile_hid_sent(ew_profile_hid_t *r, unsigned id, const uint8_t *report);

extern const uint8_t ew_hid_status_map[];
extern const uint16_t ew_hid_status_map_size;
