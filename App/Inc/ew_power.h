#pragma once
#include <stdbool.h>
#include <stdint.h>
void ew_power_task(void);
void ew_power_clock_restore(void);
void ew_power_exti(uint16_t pin);
bool ew_hw_usb_present(void);
void ew_hw_sleep_prepare(void);
void ew_hw_sleep_restore(void);
