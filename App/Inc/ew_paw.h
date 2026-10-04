#pragma once
#include "ew_app.h"
typedef struct {
    void (*clock)(bool high);
    void (*output)(bool enable);
    void (*data)(bool high);
    bool (*sample)(void);
    void (*delay_us)(uint32_t us);
} ew_paw_bus_t;
uint8_t ew_paw_read(const ew_paw_bus_t *bus, uint8_t reg);
typedef struct { uint8_t phase; uint32_t next; } ew_paw_t;
typedef uint8_t (*ew_paw_read_fn)(uint8_t reg);
void ew_paw_task(ew_paw_t *paw, ew_state_t *s, uint32_t now, ew_paw_read_fn read, void (*resync)(void));
