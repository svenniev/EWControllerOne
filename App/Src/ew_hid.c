#include "ew_hid.h"
#include <string.h>

/* HOGP: report IDs live in Report Reference descriptors, not report values. */
const uint8_t ew_hid_report_map[] = {
    0x05,0x01, 0x09,0x05, 0xA1,0x01, 0x85,0x01, /* Game Pad, report 1 */
    0x05,0x09, 0x19,0x01, 0x29,0x10, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x10, 0x81,0x02, /* sixteen buttons */
    0x05,0x01, 0x09,0x30, 0x09,0x31, 0x09,0x32, 0x09,0x35,
    0x15,0x00, 0x26,0xFF,0x0F, 0x75,0x10, 0x95,0x04, 0x81,0x02, 0xC0,
    0x05,0x01, 0x09,0x02, 0xA1,0x01, 0x85,0x02, /* Mouse, report 2 */
    0x09,0x01, 0xA1,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x03, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x03, 0x81,0x02,
    0x75,0x05, 0x95,0x01, 0x81,0x03,
    0x05,0x01, 0x09,0x30, 0x09,0x31,
    0x16,0x01,0x80, 0x26,0xFF,0x7F, 0x75,0x10, 0x95,0x02, 0x81,0x06,
    0x09,0x38, 0x15,0x81, 0x25,0x7F, 0x75,0x08, 0x95,0x01, 0x81,0x06,
    0xC0,0xC0
};
const uint16_t ew_hid_report_map_size = sizeof(ew_hid_report_map);
static void put16(uint8_t *out, uint16_t v) { out[0]=(uint8_t)v; out[1]=(uint8_t)(v>>8); }
static int32_t signed16(const uint8_t *p) { uint32_t v=p[0]|((uint32_t)p[1]<<8); return v<=32767 ? (int32_t)v : (int32_t)v-65536; }
static int64_t delta(uint32_t now, uint32_t old) {
    uint32_t d=now-old;
    return d<=INT32_MAX ? (int64_t)d : (int64_t)d-INT64_C(4294967296);
}
static int64_t clamp(int64_t n, int64_t limit) { return n>limit ? limit : n < -limit ? -limit : n; }
void ew_hid_gamepad(const ew_state_t *s, uint8_t out[EW_GAMEPAD_SIZE]) {
    put16(out, s->buttons);
    for (unsigned i=0;i<4;++i) put16(out+2+2*i, s->adc_valid ? (s->adc[i]>4095 ? 4095 : s->adc[i]) : 2048);
}
void ew_hid_motion_reset(ew_hid_motion_t *m) { memset(m,0,sizeof(*m)); }
void ew_hid_motion_update(ew_hid_motion_t *m, const ew_state_t *s) {
    if (s->paw_valid && m->optical) {
        m->pending_x=clamp(m->pending_x+delta(s->x_total,m->x), INT32_MAX);
        m->pending_y=clamp(m->pending_y+delta(s->y_total,m->y), INT32_MAX);
    }
    if (!s->paw_valid) m->pending_x=m->pending_y=0;
    m->x=s->x_total; m->y=s->y_total; m->optical=s->paw_valid;
    if (s->scroll_valid && m->scroll) {
        int32_t d=(int32_t)s->scroll_angle-m->angle;
        if (d>8192) d-=16384;
        if (d< -8192) d+=16384;
        m->wheel_fraction+=d;
        m->pending_wheel=(int32_t)clamp((int64_t)m->pending_wheel+m->wheel_fraction/512,32767);
        m->wheel_fraction%=512; /* 32 wheel steps per revolution */
    }
    if (!s->scroll_valid) m->pending_wheel=m->wheel_fraction=0;
    m->angle=s->scroll_angle; m->scroll=s->scroll_valid;
}
void ew_hid_mouse(const ew_hid_motion_t *m, const ew_state_t *s, uint8_t out[EW_MOUSE_SIZE]) {
    out[0]=(uint8_t)(((s->buttons>>3)&1) | (((s->buttons>>7)&1)<<1) | (s->scroll_pressed ? 4 : 0));
    put16(out+1,(uint16_t)clamp(m->pending_x,32767));
    put16(out+3,(uint16_t)clamp(m->pending_y,32767));
    out[5]=(uint8_t)clamp(m->pending_wheel,127);
}
void ew_hid_mouse_sent(ew_hid_motion_t *m, const uint8_t report[EW_MOUSE_SIZE]) {
    m->pending_x-=signed16(report+1); m->pending_y-=signed16(report+3);
    m->pending_wheel-=report[5]<128 ? report[5] : (int32_t)report[5]-256;
}
