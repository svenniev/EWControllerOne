#include "ew_features.h"
#include <string.h>
/* Only count real button presses and confirmed rotation. In particular,
 * stationary wheel readings can wander by hundreds of counts. */
bool ew_sleep_due(ew_activity_t *a, ew_state_t *s, uint32_t now, uint32_t seconds, bool usb) {
    if (!a->initialized) {
        *a=(ew_activity_t){.last=now, .initialized=true};
    }
    bool active=s->buttons!=0 || s->scroll_pressed;
    if (!s->imu_valid || now-s->imu_sample_ms>40) {
        a->gyro_candidate=false;
    } else if (s->imu_sample_ms!=a->sample_ms) {
        /* 100 Hz, +/-250 deg/s. Ignore isolated spikes and repeated polls
         * of one sample. Accept rotation about any axis above 5 deg/s. */
        bool rotating=false;
        for (unsigned i=0;i<3;++i)
            if (s->gyro[i]>655 || s->gyro[i]<-655) rotating=true;
        if (rotating && a->gyro_candidate && s->imu_sample_ms-a->sample_ms<=40) active=true;
        a->sample_ms=s->imu_sample_ms;
        a->gyro_candidate=rotating;
    }
    if (active || s->timer.editing || s->timer.remaining_ms || s->feedback_active) a->last=now;
    s->idle_ms=now-a->last;
    return !usb && seconds && !s->ir_busy && !s->motor_left && !s->motor_right &&
           s->idle_ms>=seconds*1000u;
}

uint16_t ew_battery_sample(ew_battery_t *b, uint32_t now, uint16_t mv) {
    if (!b->samples || now-b->bucket_at>=15000) {
        memset(b,0,sizeof(*b));
        b->bucket_at=now;
    }
    while (now-b->bucket_at>=100) {
        b->bucket_at+=100;
        b->index=(uint16_t)((b->index+1)%150);
        b->total-=b->sum[b->index]; b->sum[b->index]=0;
        b->samples-=b->count[b->index]; b->count[b->index]=0;
    }
    b->sum[b->index]+=mv; ++b->count[b->index];
    b->total+=mv; ++b->samples;
    return (uint16_t)((b->total+b->samples/2)/b->samples);
}

void ew_charger_update(ew_charger_t *c, uint32_t now, ew_usb_sample_t usb) {
    if (!usb.present) { *c=(ew_charger_t){0}; return; }
    ew_port_t previous=c->port;
    uint32_t elapsed=now-c->phase_at;
    /* STM32WB HAL_PCDEx_BCD_VBUSDetect timing, without blocking the main loop.
     * Only two positive tests authorize ILIM. A silent cable proves nothing. */
    if (!c->present) {
        c->attached_at=now;
        c->port=EW_PORT_SETTLE;
    } else if (usb.connected || usb.mounted || usb.suspended) {
        c->port=EW_PORT_DATA; /* host traffic overrides a detector result */
    } else if (c->port!=EW_PORT_DEDICATED && now-c->attached_at>=1000) {
        c->port=EW_PORT_DATA;
    } else if (c->port==EW_PORT_SETTLE && elapsed>=350) {
        c->port=EW_PORT_PRIMARY;
    } else if (c->port==EW_PORT_PRIMARY && elapsed>=50) {
        c->port=usb.primary && !usb.proprietary ? EW_PORT_GAP : EW_PORT_DATA;
    } else if (c->port==EW_PORT_GAP && elapsed>=50) {
        c->port=EW_PORT_SECONDARY;
    } else if (c->port==EW_PORT_SECONDARY && elapsed>=50) {
        c->port=usb.secondary ? EW_PORT_DEDICATED : EW_PORT_DATA;
    }
    if (previous!=c->port) c->phase_at=now;
    c->present=true;
    c->configured=c->port==EW_PORT_DATA && usb.mounted && !usb.suspended;
    c->charge=!usb.suspended && now-c->attached_at>=150;
    c->ilim=c->port==EW_PORT_DEDICATED && c->charge;
}

void ew_battery_colors(uint32_t rgb[8], uint32_t now, const ew_state_t *s) {
    if (!s->battery_valid) return;
    if (s->pgood_n && s->battery_mv<ew_settings_live.word[EG_BAT_LOW]) {
        memset(rgb,0,8*sizeof(*rgb));
        if ((now%500)<250) rgb[0]=s->battery_mv<ew_settings_live.word[EG_BAT_CRITICAL] ? 0x800000 : 0x804000;
    } else if (s->charging) {
        memset(rgb,0,8*sizeof(*rgb));
        if (s->en2 && !s->en1) rgb[3]=0x004040; /* Function: ILIM selected */
        unsigned level=s->battery_percent*12u/100u;
        const uint32_t colors[]={0x800000,0x804000,0x808000,0x008000};
        for (unsigned i=0;i<4;++i) { unsigned n=level>3*i ? level-3*i : 0; rgb[4+i]=colors[n>3 ? 3 : n]; }
    }
}
uint8_t ew_motor_scaled(unsigned demand, unsigned cap) {
    if (demand>100) demand=100;
    if (cap>100) cap=100;
    return (uint8_t)(demand*cap/100); /* floor: never exceed the cap */
}
unsigned ew_ir_encode(const uint32_t *c, uint16_t pulses[68]) {
    if (!c[EI_PROTOCOL]) return 0;
    if (c[EI_PROTOCOL]==3) {
        unsigned n=c[EI_LENGTH]; if (!n || n>63 || !(n&1)) return 0;
        for (unsigned i=0;i<n;++i) pulses[i]=(uint16_t)c[EI_PULSES+i];
        return n;
    }
    if (c[EI_PROTOCOL]>2) return 0;
    pulses[0]=c[EI_PROTOCOL]==1 ? 4500 : 9000; pulses[1]=4500;
    for (unsigned i=0;i<32;++i) { pulses[2+2*i]=560; pulses[3+2*i]=(c[EI_CODE]&(1u<<(31-i))) ? 1690 : 560; }
    pulses[66]=560; return 67; /* legacy display-code order, MSB first */
}
