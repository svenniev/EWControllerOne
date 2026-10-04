#include "ew_paw.h"
/* PAW3205 register map + PAW3204 family timing; see docs/hardware.md. */
uint8_t ew_paw_read(const ew_paw_bus_t *b, uint8_t reg) {
    b->clock(true); b->data(true); b->output(true);
    reg &= 0x7F;
    for (unsigned bit=0;bit<8;++bit) {
        b->clock(false); b->data((reg & 0x80) != 0); b->delay_us(2);
        b->clock(true); b->delay_us(2); reg <<= 1;
    }
    /* Last address held for 4 us since its falling edge (tHOLD >=3 us). */
    b->output(false); b->delay_us(2);
    uint8_t value = 0;
    for (unsigned bit=0;bit<8;++bit) {
        b->clock(false); b->delay_us(2);
        /* Sample immediately before rising edge; final rising edge releases SDIO. */
        value = (uint8_t)((value<<1) | b->sample());
        b->clock(true); b->delay_us(2);
    }
    b->delay_us(4); /* leave line released, weak pull-up prevents floating */
    return value;
}
void ew_paw_task(ew_paw_t *paw, ew_state_t *s, uint32_t now, ew_paw_read_fn read, void (*resync)(void)) {
    if (!ew_due(now, paw->next)) return;
    if (!paw->phase) {
        resync(); paw->phase = 1; paw->next = now+500; s->paw_valid = false; return;
    }
    s->paw_id1 = read(0); s->paw_id2 = read(1);
    if (s->paw_id1 != 0x30 || (s->paw_id2 & 0xF0) != 0xD0) {
        ++s->paw_errors; s->paw_valid = false; s->dx = s->dy = 0;
        paw->phase = 0; paw->next = now+500; return;
    }
    s->paw_status = read(2);
    /* Always finish the motion latch transaction in status, X, Y order. */
    int8_t x = (int8_t)read(3), y = (int8_t)read(4);
    s->paw_quality = read(7);
    s->dx = (s->paw_status & 0x80) ? x : 0;
    s->dy = (s->paw_status & 0x80) ? y : 0;
    s->x_total += (uint32_t)(int32_t)s->dx;
    s->y_total += (uint32_t)(int32_t)s->dy;
    if (s->paw_status & 0x18) ++s->paw_overflows;
    s->paw_valid = true; paw->next = now+5;
}
