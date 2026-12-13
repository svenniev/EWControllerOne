#pragma once
#include <stdbool.h>
#include <stdint.h>
void ew_ir_init(void);
void ew_ir_task(uint32_t now);
void ew_ir_stop(void);
void ew_ir_irq(void);
