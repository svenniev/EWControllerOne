#pragma once
#include <stdint.h>
#include <stdbool.h>
void tud_task(void);
bool tud_cdc_connected(void);
bool tud_suspended(void);
bool tud_mounted(void);
uint32_t tud_cdc_write(const void *data, uint32_t size);
uint32_t tud_cdc_write_flush(void);
uint32_t tud_cdc_available(void);
uint32_t tud_cdc_read(void *data, uint32_t size);
void tud_cdc_read_flush(void);
bool tud_cdc_write_clear(void);
