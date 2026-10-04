#pragma once
#include "ew_app.h"
typedef bool (*ew_read_fn)(uint8_t address, uint8_t reg, uint8_t *data, uint16_t size);
typedef bool (*ew_write_fn)(uint8_t address, uint8_t reg, uint8_t data);
typedef struct { uint8_t phase; uint32_t next, sampled; } ew_imu_t;
void ew_imu_task(ew_imu_t *imu, ew_state_t *s, uint32_t now, ew_read_fn read, ew_write_fn write);

void ew_scroll_task(uint32_t *next, ew_state_t *s, uint32_t now, ew_read_fn read);
