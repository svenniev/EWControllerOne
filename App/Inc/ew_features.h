#pragma once
#include "ew_app.h"
#include "ew_profiles.h"
typedef struct {
    uint32_t last, sample_ms;
    bool initialized, gyro_candidate;
} ew_activity_t;
bool ew_sleep_due(ew_activity_t *a, ew_state_t *s, uint32_t now, uint32_t seconds, bool usb);
/* 150 rolling 100 ms buckets, including every successful ADC sample. */
typedef struct {
    uint32_t sum[150], total, bucket_at;
    uint16_t count[150], samples, index;
} ew_battery_t;
uint16_t ew_battery_sample(ew_battery_t *b, uint32_t now, uint16_t mv);
typedef enum {
    EW_PORT_OFF, EW_PORT_SETTLE, EW_PORT_PRIMARY, EW_PORT_GAP,
    EW_PORT_SECONDARY, EW_PORT_DATA, EW_PORT_DEDICATED
} ew_port_t;
typedef struct {
    uint32_t attached_at, phase_at;
    ew_port_t port;
    bool present, charge, configured, ilim;
} ew_charger_t;
typedef struct {
    bool present, connected, mounted, suspended;
    bool primary, proprietary, secondary;
} ew_usb_sample_t;
void ew_charger_update(ew_charger_t *c, uint32_t now, ew_usb_sample_t usb);
void ew_battery_colors(uint32_t rgb[8], uint32_t now, const ew_state_t *s);
unsigned ew_ir_encode(const uint32_t *config, uint16_t pulses[68]);
uint8_t ew_motor_scaled(unsigned demand, unsigned cap);
void ew_oled_render(uint8_t pixels[1024], unsigned height, const ew_state_t *s, bool ble, uint32_t now);
