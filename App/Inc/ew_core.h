#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define EW_LINE_MAX 96
typedef struct { char data[EW_LINE_MAX]; size_t len; bool bad, cr; } ew_line_t;
/* 0: incomplete, 1: complete, -1: rejected. Consume data before next feed. */
int ew_line_feed(ew_line_t *line, char ch);
bool ew_u32(const char *s, uint32_t *value);
bool ew_due(uint32_t now, uint32_t deadline);

typedef struct { uint16_t stable, candidate; uint32_t changed[16]; } ew_buttons_t;
uint16_t ew_buttons_update(ew_buttons_t *buttons, uint16_t raw, uint32_t now);
bool ew_matrix_ghost(uint16_t raw);

uint16_t ew_battery_mv(uint16_t raw, uint16_t vdda_mv);
uint8_t ew_battery_percent(uint16_t mv);

typedef struct {
    uint32_t remaining_ms, total_ms, last, repeat_at;
    uint16_t consumed, direction;
    bool editing;
} ew_timer_t;
bool ew_timer_update(ew_timer_t *timer, uint16_t buttons, bool ghost, uint32_t now);

#define EW_LED_WORDS (1 + 8*24 + 256)
void ew_led_profile(uint32_t words[EW_LED_WORDS], const uint32_t rgb[8]);
void ew_led_colors(uint32_t words[EW_LED_WORDS]);

typedef struct { uint32_t until[2], startup_at; uint8_t duty[2], startup, pulses; } ew_motors_t;
void ew_motor_feedback(ew_motors_t *m, uint32_t now, bool alarm);
bool ew_motor_feedback_tick(ew_motors_t *m, uint32_t now, bool fault);
bool ew_motor_run(ew_motors_t *m, unsigned side, uint32_t duration, uint32_t now, bool connected, bool fault);
bool ew_motor_run_duty(ew_motors_t *m, unsigned side, uint32_t duration, unsigned duty, uint32_t now, bool connected, bool fault);
void ew_motor_stop(ew_motors_t *m);
void ew_motor_startup_arm(ew_motors_t *m);
bool ew_motor_startup_tick(ew_motors_t *m, uint32_t now, bool initialized, bool fault);
void ew_motor_tick(ew_motors_t *m, uint32_t now, bool connected, bool fault);
uint16_t ew_motor_ccr(uint8_t duty);

typedef struct {
    uint16_t samples[32]; uint32_t sum; uint8_t count, index;
    int32_t zero, scale; bool tared, calibrated;
} ew_strain_t;
void ew_strain_push(ew_strain_t *s, uint16_t raw);
uint16_t ew_strain_mean(const ew_strain_t *s);
bool ew_strain_tare(ew_strain_t *s);
bool ew_strain_calibrate(ew_strain_t *s, uint32_t known_mn);
int32_t ew_strain_force(const ew_strain_t *s);
