#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Versioned wire format: uint32 little-endian words, never native structs. */
#define EW_SETTINGS_SCHEMA 2u
#define EW_PROFILE_COUNT 5u
#define EW_PROFILE_WORDS 160u
#define EW_CAL_WORDS 32u
#define EW_LEGACY_WORDS (EW_CAL_WORDS + EW_PROFILE_COUNT*EW_PROFILE_WORDS)
#define EW_SETTINGS_WORDS (EW_LEGACY_WORDS + 160u)
/* Global hardware settings appended without moving any profile field. */
enum { EG_OLED=832, EG_WIDTH, EG_HEIGHT, EG_ADDRESS, EG_SLEEP_SECONDS,
       EG_BAT_LOW, EG_BAT_CRITICAL, EG_MOTOR_CAP, EG_RESERVED=840, EG_IR=848 };
#define EW_IR_WORDS 72u
enum { EI_PROTOCOL, EI_CODE, EI_REPEATS, EI_GAP_MS, EI_LENGTH, EI_CARRIER, EI_PULSES=8 };
extern bool ew_settings_migrated;
#define EW_SETTINGS_BYTES (EW_SETTINGS_WORDS*4u)
#define EW_SETTINGS_BANK_SIZE 16384u
#define EW_SETTINGS_BASE 0x08078000u
#define EW_ACTION_COUNT 22u
#define EW_DEVICE_GAMEPAD 1u
#define EW_DEVICE_MOUSE 2u
#define EW_DEVICE_KEYBOARD 4u
/* EP_JOY_KEYS wire values, shared by every profile. */
enum {
    EW_JOY_NONE=0, EW_JOY_THRESHOLD_ARROWS=1, EW_JOY_INTERPOLATED_ARROWS=2,
    EW_JOY_THRESHOLD_WASD=3, EW_JOY_INTERPOLATED_WASD=4
};
enum {
    EP_TRANSPORT, EP_DEVICES, EP_JOY_KEYS, EP_JOY_THRESHOLD, EP_BALL_MODE,
    EP_MOUSE_GAIN, EP_STICK_GAIN, EP_RELAX_MS, EP_PRESSURE_FLAGS,
    EP_PRESSURE_THRESHOLD, EP_PRESSURE_HYST, EP_PRESSURE_MIN_GAIN,
    EP_SCROLL_DIVISOR, EP_GYRO_MODE, EP_GYRO_BUTTON, EP_GYRO_GAIN,
    EP_GESTURE_DPS, EP_GESTURE_MS, EP_GESTURE_COOLDOWN, EP_PULSE_MS,
    EP_ACTIONS=32, EP_LEDS=120, EP_NAME=128
};
/* Calibration words 0..15: min, centre, max, deadzone for raw ADC[0..3].
 * 16/17: pressure unloaded/full ADC (full < unloaded). 18/19: strain zero/
 * signed micro-newtons per count; 20: tared/calibrated bits. Others zero. */
typedef struct { uint32_t word[EW_SETTINGS_WORDS]; } ew_settings_t;
typedef struct {
    bool (*read)(uint32_t offset, void *data, size_t size);
    bool (*erase)(unsigned bank);
    bool (*program)(uint32_t offset, const uint8_t data[8]);
    bool (*random)(uint8_t data[32]);
} ew_settings_io_t;
extern ew_settings_t ew_settings_live, ew_settings_saved, ew_settings_edit;
extern bool ew_settings_editing, ew_settings_persisted;
extern uint32_t ew_settings_generation;
void ew_settings_defaults(ew_settings_t *s);
bool ew_settings_validate(const ew_settings_t *s, unsigned *bad_word);
uint32_t ew_settings_crc(const ew_settings_t *s);
uint32_t ew_crc32(const void *data, size_t size);
void ew_settings_load(const ew_settings_io_t *io);
bool ew_settings_save(const ew_settings_io_t *io, uint32_t expected_crc);
void ew_settings_begin(void);
void ew_settings_cancel(void);
const uint32_t *ew_profile(unsigned slot);
void ew_profile_name(const uint32_t *profile, char name[33]);
uint16_t ew_calibrated_axis(unsigned channel, uint16_t raw);
uint16_t ew_calibrated_pressure(uint16_t raw);
void ew_profile_identity(unsigned slot, const uint32_t uid[3], uint8_t address[6]);
extern const ew_settings_io_t ew_settings_flash;

bool ew_settings_ecc_nmi(void);

extern uint8_t ew_ble_master_keys[32]; /* private: never exported in settings */
extern bool ew_ble_keys_ready, ew_ble_keys_persisted;
