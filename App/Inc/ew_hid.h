#pragma once
#include "ew_app.h"
#define EW_GAMEPAD_SIZE 18
#define EW_MOUSE_SIZE 6
extern const uint8_t ew_hid_report_map[];
extern const uint16_t ew_hid_report_map_size;
extern const uint8_t ew_hid_gamepad_map[];
extern const uint16_t ew_hid_gamepad_map_size;
const uint8_t *ew_hid_descriptor(bool mouse, uint16_t *size);
typedef struct {
    uint32_t x, y;
    uint16_t angle;
    bool optical, scroll;
    int64_t pending_x, pending_y;
    int32_t wheel_fraction, pending_wheel;
    int16_t stick_x, stick_y;
    uint32_t stick_at;
    uint32_t gyro_at;
    bool gyro_clock;
    uint8_t gyro_samples;
    int32_t gyro_bias[3];
    int64_t gyro_fraction[2];
} ew_hid_motion_t;
void ew_hid_gamepad(const ew_state_t *s, uint8_t out[EW_GAMEPAD_SIZE]);
void ew_hid_gamepad_stick(ew_hid_motion_t *m, const ew_state_t *s, uint32_t now, uint8_t out[EW_GAMEPAD_SIZE]);
void ew_hid_motion_reset(ew_hid_motion_t *m);
void ew_hid_motion_update(ew_hid_motion_t *m, const ew_state_t *s);
void ew_hid_mouse(const ew_hid_motion_t *m, const ew_state_t *s, uint8_t out[EW_MOUSE_SIZE]);
void ew_hid_ble_mouse(const ew_hid_motion_t *m, const ew_state_t *s, uint8_t out[EW_MOUSE_SIZE]);
void ew_hid_mouse_sent(ew_hid_motion_t *m, const uint8_t report[EW_MOUSE_SIZE]);
void ew_hid_gyro_mouse(ew_hid_motion_t *m, const ew_state_t *s, uint32_t now);

void ew_hid_gyro_mouse_gain(ew_hid_motion_t *m, const ew_state_t *s, uint32_t now, uint32_t gain);
