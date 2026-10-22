#include "ew_core.h"
#include <limits.h>
int ew_line_feed(ew_line_t *line, char ch) {
    if (ch == '\n') {
        int result = line->bad ? -1 : 1;
        line->data[line->len] = 0;
        line->len = 0; line->bad = false; line->cr = false;
        return result;
    }
    if (ch == '\r' && !line->cr) { line->cr = true; return 0; }
    if (line->cr) line->bad = true;
    if (ch < 32 || ch > 126 || line->len >= EW_LINE_MAX - 1) line->bad = true;
    if (!line->bad) line->data[line->len++] = ch;
    return 0;
}
bool ew_u32(const char *s, uint32_t *value) {
    uint32_t n = 0;
    if (!s || !*s) return false;
    for (; *s; ++s) {
        if (*s < '0' || *s > '9' || n > (UINT32_MAX - (uint32_t)(*s - '0')) / 10) return false;
        n = n * 10 + (uint32_t)(*s - '0');
    }
    *value = n; return true;
}
bool ew_due(uint32_t now, uint32_t deadline) { return (int32_t)(now - deadline) >= 0; }

uint16_t ew_buttons_update(ew_buttons_t *b, uint16_t raw, uint32_t now) {
    for (unsigned i = 0; i < 16; ++i) {
        uint16_t mask = (uint16_t)(1u << i);
        if ((raw ^ b->candidate) & mask) {
            b->candidate ^= mask; b->changed[i] = now;
        } else if ((uint32_t)(now - b->changed[i]) >= 20) {
            b->stable = (uint16_t)((b->stable & ~mask) | (raw & mask));
        }
    }
    return b->stable;
}
bool ew_matrix_ghost(uint16_t raw) {
    for (unsigned a=0; a<4; ++a) for (unsigned b=a+1; b<4; ++b) {
        unsigned shared = ((raw >> (4*a)) & (raw >> (4*b))) & 15;
        if (shared & (shared-1)) return true;
    }
    return false;
}

uint16_t ew_battery_mv(uint16_t raw, uint16_t vdda_mv) {
    return (uint16_t)(((uint64_t)raw * vdda_mv * 147 + 204750) / 409500);
}

uint8_t ew_battery_percent(uint16_t mv) {
    /* Approximate resting 1S Li-ion curve, not a coulomb counter. */
    static const uint16_t volts[]={3300,3500,3600,3700,3800,3900,4000,4100,4200};
    static const uint8_t level[]={0,5,10,25,50,70,85,95,100};
    if (mv<=volts[0]) return 0;
    for (unsigned i=1;i<sizeof(level);++i) if (mv<volts[i])
        return (uint8_t)(level[i-1]+(mv-volts[i-1])*(level[i]-level[i-1])/(volts[i]-volts[i-1]));
    return 100;
}

void ew_rainbow(uint8_t phase, uint32_t words[EW_LED_WORDS]) {
    words[0] = 0; /* leading low slot for deterministic DMA/preload startup */
    for (unsigned led=0; led<8; ++led) {
        unsigned h = (uint8_t)(phase + led*32), r, g, b;
        if (h < 85) { r = 255-h*3; g = h*3; b = 0; }
        else if (h < 170) { h-=85; r=0; g=255-h*3; b=h*3; }
        else { h-=170; r=h*3; g=0; b=255-h*3; }
        uint32_t grb = ((g/20)<<16) | ((r/20)<<8) | (b/20);
        for (unsigned bit=0; bit<24; ++bit)
            words[1+led*24+bit] = grb & (1u << (23-bit)) ? 40 : 20;
    }
    for (unsigned i=1+8*24; i<EW_LED_WORDS; ++i) words[i]=0;
}

bool ew_motor_run(ew_motors_t *m, unsigned side, uint32_t duration, uint32_t now, bool connected, bool fault) {
    if (side > 1 || duration < 1 || duration > 2000 || !connected || fault) return false;
    m->duty[side] = 10; m->until[side] = now+duration; return true;
}
void ew_motor_tick(ew_motors_t *m, uint32_t now, bool connected, bool fault) {
    for (unsigned i=0;i<2;++i)
        if (!connected || fault || ew_due(now, m->until[i])) m->duty[i] = 0;
}
uint16_t ew_motor_ccr(uint8_t duty) { return (uint16_t)((duty > 60 ? 60 : duty)*32); }

void ew_strain_push(ew_strain_t *s, uint16_t raw) {
    if (s->count == 32) s->sum -= s->samples[s->index]; else ++s->count;
    s->samples[s->index] = raw; s->sum += raw; s->index = (uint8_t)((s->index+1)%32);
}
uint16_t ew_strain_mean(const ew_strain_t *s) { return s->count ? (uint16_t)(s->sum/s->count) : 0; }
bool ew_strain_tare(ew_strain_t *s) {
    uint16_t mean = ew_strain_mean(s);
    if (s->count != 32 || mean < 5 || mean > 4090) return false;
    s->zero = mean; s->tared = true; s->scale = 0; s->calibrated = false; return true;
}
bool ew_strain_calibrate(ew_strain_t *s, uint32_t known_mn) {
    uint16_t mean = ew_strain_mean(s);
    int32_t delta = (int32_t)mean-s->zero;
    if (!s->tared || s->count != 32 || mean < 5 || mean > 4090 ||
        (delta > -8 && delta < 8) || !known_mn || known_mn > 100000) return false;
    s->scale = (int32_t)((int64_t)known_mn*1000/delta);
    s->calibrated = true; return true;
}
int32_t ew_strain_force(const ew_strain_t *s) {
    return s->calibrated ? (int32_t)(((int64_t)ew_strain_mean(s)-s->zero)*s->scale/1000) : 0;
}
