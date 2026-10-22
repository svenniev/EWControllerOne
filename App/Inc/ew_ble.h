#pragma once
#include <stdint.h>
/* 0 waiting for CPU2, 1 initializing, 2 advertising, 3 connected, 4 error,
 * 5 CPU2 unavailable. USB diagnostics continue in all states. */
void ew_ble_task(void);
void ew_ble_wait_evt(uint32_t event);
