#include "ew_core.h"
#include "ew_mode.h"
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

/* The countdown uses elapsed milliseconds so a delayed poll doesn't lose time.
 * The caller keeps STOP2 inhibited until the final feedback pulse finishes. */
bool ew_timer_update(ew_timer_t *t, uint16_t buttons, bool ghost, uint32_t now) {
    const uint32_t step=15000, maximum=360000000u-15000u; /* 99:59:45 */
    bool expired=false;
    if (!t->editing && t->remaining_ms) {
        uint32_t elapsed=now-t->last;
        if (elapsed>=t->remaining_ms) { t->remaining_ms=t->total_ms=0; expired=true; }
        else t->remaining_ms-=elapsed;
    }
    t->last=now;
    if (ghost) { t->direction=0; return expired; }
    t->consumed&=buttons;
    if (!(buttons&EW_BUTTON_FUNCTION)) {
        if (t->editing) { t->editing=false; t->total_ms=t->remaining_ms; }
        t->direction=0;
        return expired;
    }
    uint16_t d=buttons&(EW_BUTTON_UP|EW_BUTTON_DOWN);
    if (d) t->consumed|=EW_BUTTON_FUNCTION|d;
    if (d!=EW_BUTTON_UP && d!=EW_BUTTON_DOWN) { t->direction=0; return expired; }
    if (d!=t->direction || ew_due(now,t->repeat_at)) {
        t->repeat_at=now+(d!=t->direction ? 500 : 100);
        t->direction=d;
        t->editing=true;
        if (d==EW_BUTTON_UP)
            t->remaining_ms=t->remaining_ms>maximum-step ? maximum : t->remaining_ms+step;
        else t->remaining_ms=t->remaining_ms>step ? t->remaining_ms-step : 0;
    }
    return expired;
}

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

void ew_led_colors(uint32_t words[EW_LED_WORDS]) {
    words[0] = 0; /* leading low slot for deterministic DMA/preload startup */
    /* GRB, at the existing approximately 12/255 brightness. */
    static const uint32_t colors[]={0x000C0C,0x000C0C,0x000C0C,0x000C0C,
                                    0x0C0C00,0x00000C,0x000C00,0x0C0000};
    for (unsigned led=0; led<8; ++led) {
        for (unsigned bit=0; bit<24; ++bit)
            words[1+led*24+bit] = colors[led] & (1u << (23-bit)) ? 40 : 20;
    }
    for (unsigned i=1+8*24; i<EW_LED_WORDS; ++i) words[i]=0;
}

void ew_led_profile(uint32_t words[EW_LED_WORDS], const uint32_t rgb[8]) {
    words[0]=0;
    for (unsigned led=0;led<8;++led) {
        uint32_t grb=((rgb[led]&0xFF00)<<8)|((rgb[led]>>8)&0xFF00)|(rgb[led]&255);
        for (unsigned bit=0;bit<24;++bit) words[1+led*24+bit]=(grb&(1u<<(23-bit))) ? 40 : 20;
    }
    for (unsigned i=193;i<EW_LED_WORDS;++i) words[i]=0;
}

bool ew_motor_run(ew_motors_t *m, unsigned side, uint32_t duration, uint32_t now, bool connected, bool fault) {
    return ew_motor_run_duty(m,side,duration,10,now,connected,fault);
}
bool ew_motor_run_duty(ew_motors_t *m, unsigned side, uint32_t duration, unsigned duty, uint32_t now, bool connected, bool fault) {
    if (side > 1 || duration < 1 || duration > 2000 || duty<1 || duty>100 || !connected || fault) return false;
    if (m->startup==1 || m->startup==2 || m->pulses) ew_motor_stop(m);
    m->duty[side] = (uint8_t)duty; m->until[side] = now+duration; return true;
}
void ew_motor_stop(ew_motors_t *m) {
    m->duty[0]=m->duty[1]=0; m->startup=3; m->pulses=0;
}
void ew_motor_feedback(ew_motors_t *m, uint32_t now, bool alarm) {
    ew_motor_stop(m);
    m->pulses=alarm ? 5 : 1;
    m->startup_at=now;
}
bool ew_motor_feedback_tick(ew_motors_t *m, uint32_t now, bool fault) {
    if (!m->pulses) return false;
    uint32_t elapsed=now-m->startup_at;
    if (fault || elapsed>=500u*m->pulses-250u) { ew_motor_stop(m); return false; }
    m->duty[0]=m->duty[1]=(elapsed%500u<250u) ? 100 : 0;
    m->until[0]=m->until[1]=now+250u-elapsed%250u;
    return true;
}
void ew_motor_startup_arm(ew_motors_t *m) {
    ew_motor_stop(m); m->startup=1;
}
bool ew_motor_startup_tick(ew_motors_t *m, uint32_t now, bool initialized, bool fault) {
    if (m->startup!=1 && m->startup!=2) return false;
    if (fault) { ew_motor_stop(m); return false; }
    if (m->startup==1) {
        if (!initialized) return false;
        m->startup=2; m->startup_at=now;
    }
    uint32_t elapsed=now-m->startup_at;
    if (elapsed>=750) { ew_motor_stop(m); return false; }
    if (elapsed>=250 && elapsed<500) { m->duty[0]=m->duty[1]=0; return true; }
    unsigned side=elapsed>=500;
    m->duty[side]=100; m->duty[1-side]=0;
    m->until[side]=m->startup_at+(side ? 750 : 250);
    return true;
}
void ew_motor_tick(ew_motors_t *m, uint32_t now, bool connected, bool fault) {
    for (unsigned i=0;i<2;++i)
        if (!connected || fault || ew_due(now, m->until[i])) m->duty[i] = 0;
}
uint16_t ew_motor_ccr(uint8_t duty) { return (uint16_t)((duty > 100 ? 100 : duty)*32); }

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
