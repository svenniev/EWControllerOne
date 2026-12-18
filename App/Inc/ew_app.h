#pragma once
#include "ew_core.h"
#define EW_FW_MAJOR 1u
#define EW_FW_MINOR 6u
#define EW_FW_PATCH 0u
typedef struct {
    ew_timer_t timer;
    uint32_t reset_flags;
    uint8_t battery_percent;
    bool charging, usb_active, battery_valid, motor_enabled, feedback_active;
    uint16_t buttons, adc[4], battery_raw, battery_mv, vdda_mv, strain_raw;
    bool scroll_pressed, led_ok, matrix_ghost, adc_valid, imu_valid, scroll_valid, paw_valid;
    uint8_t en1, en2, nce, pgood_n, chg_n, int1, int2, fault_n, scroll_push_n;
    uint8_t last_bq[5];
    uint32_t last_supply_ms;
    int16_t accel[3], gyro[3], temperature;
    uint16_t scroll_angle;
    uint8_t imu_address, imu_id, paw_id1, paw_id2, paw_status, paw_quality, paw_motion_n;
    int8_t dx, dy;
    uint32_t paw_overflows, x_total, y_total, imu_errors, scroll_errors, paw_errors;
    int32_t strain_zero, strain_mn;
    int32_t strain_scale;
    bool strain_calibrated, strain_ready, strain_tared;
    uint8_t motor_left, motor_right;
    uint8_t motor_pin_left, motor_pin_right;
    uint16_t motor_ccr_left, motor_ccr_right;
    uint8_t ble_state, ble_error, ble_stage, ble_encrypted, ble_subscribed;
    uint32_t ble_reports;
    bool oled_active, ir_ready, ir_busy, motion_wake_ready;
    uint8_t power_state, wake_reason;
    uint32_t oled_errors, ir_frames, ir_errors, sleep_count, wake_count;
    uint32_t idle_ms, imu_sample_ms;
} ew_state_t;
extern ew_state_t ew_state;
void ew_boot_prepare(void);
void ew_app_init(void);
void ew_app_task(void);
void ew_usb_init(void);
void ew_usb_claim_clock(void);
void ew_usb_task(void);
uint16_t ew_hw_boot_buttons(bool *ghost);
void ew_hw_init(void);
void ew_hw_task(uint32_t now);

bool ew_haptic_run(unsigned side, uint32_t duration);
bool ew_haptic_run_duty(unsigned side, uint32_t duration, unsigned duty);
void ew_haptic_startup_arm(void);
void ew_haptic_wake(void);
void ew_haptic_stop(void);

bool ew_strain_command(bool tare, uint32_t known_mn);
