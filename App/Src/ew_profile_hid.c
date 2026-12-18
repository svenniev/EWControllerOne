#include "ew_profile_hid.h"
#include "ew_mode.h"
#include <string.h>

const uint8_t *ew_hid_profile_descriptor(uint8_t devices, uint16_t *size) {
    static uint8_t descriptor[256]; unsigned n=0;
    if (devices&1) { memcpy(descriptor,ew_hid_gamepad_map,ew_hid_gamepad_map_size); n+=ew_hid_gamepad_map_size; }
    if (devices&2) {
        unsigned length=ew_hid_report_map_size-ew_hid_gamepad_map_size;
        memcpy(descriptor+n,ew_hid_report_map+ew_hid_gamepad_map_size,length); n+=length;
    }
    if (devices&4) { memcpy(descriptor+n,ew_hid_keyboard_map,ew_hid_keyboard_map_size); n+=ew_hid_keyboard_map_size; }
    *size=(uint16_t)n; return descriptor;
}
static int64_t bound(int64_t v, int64_t limit) { return v>limit ? limit : v< -limit ? -limit : v; }
static void put16(uint8_t *p, uint16_t v) { p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static uint32_t root(uint64_t n) {
    uint64_t bit=UINT64_C(1)<<62, result=0;
    while (bit>n) bit>>=2;
    while (bit) { if (n>=result+bit) { n-=result+bit; result=(result>>1)+bit; } else result>>=1; bit>>=2; }
    return (uint32_t)result;
}
void ew_profile_hid_reset(ew_profile_hid_t *r) { memset(r,0,sizeof(*r)); r->gesture_armed=true; }
static void key(uint8_t *out, uint32_t usage) {
    if (usage>=0xE0 && usage<=0xE7) out[0]|=(uint8_t)(1u<<(usage-0xE0));
    else if (usage>=4 && usage<224) out[1+usage/8]|=(uint8_t)(1u<<(usage%8));
}
static void start_pulse(ew_profile_hid_t *r, unsigned input, uint32_t now, const uint32_t *p) {
    r->pulse_mask|=1u<<input; r->pulse_ack[input]=0; r->pulse_until[input]=now+p[EP_PULSE_MS];
}
static uint32_t gestures(ew_profile_hid_t *r, const ew_state_t *s, uint32_t now, const uint32_t *p) {
    if (!s->imu_valid || p[EP_GYRO_MODE]!=3) { r->gesture_candidate=0; r->gesture_armed=true; return 0; }
    int32_t x=-(int32_t)s->gyro[2], y=s->gyro[0];
    int32_t threshold=(int32_t)p[EP_GESTURE_DPS]*131;
    if (x<threshold/2 && x> -threshold/2 && y<threshold/2 && y> -threshold/2 && ew_due(now,r->gesture_until)) r->gesture_armed=true;
    unsigned candidate=x>threshold ? 2 : x< -threshold ? 1 : y>threshold ? 4 : y< -threshold ? 3 : 0;
    if (!r->gesture_armed || !candidate) { r->gesture_candidate=0; return 0; }
    if (candidate!=r->gesture_candidate) { r->gesture_candidate=(uint8_t)candidate; r->gesture_at=now; return 0; }
    if ((uint32_t)(now-r->gesture_at)<p[EP_GESTURE_MS]) return 0;
    r->gesture_armed=false; r->gesture_candidate=0; r->gesture_until=now+p[EP_GESTURE_COOLDOWN];
    return 1u<<(17+candidate); /* 18 left, 19 right, 20 up, 21 down */
}
static void joystick_keys(ew_profile_hid_t *r, const uint32_t *p, const int32_t joy[2],
                          uint32_t now, uint32_t dt) {
    /* HID keyboard usages in signed axis order: left, right, up, down. */
    static const uint8_t arrows[]={0x50,0x4F,0x52,0x51};
    static const uint8_t wasd[]={0x04,0x07,0x1A,0x16};
    uint32_t mode=p[EP_JOY_KEYS];
    if (mode==EW_JOY_NONE) return;
    const uint8_t *usages=(mode==EW_JOY_THRESHOLD_WASD || mode==EW_JOY_INTERPOLATED_WASD) ? wasd : arrows;
    if (mode==EW_JOY_THRESHOLD_ARROWS || mode==EW_JOY_THRESHOLD_WASD) {
        int32_t threshold=(int32_t)p[EP_JOY_THRESHOLD];
        for (unsigned i=0;i<2;++i) {
            if (joy[i]>threshold || joy[i]< -threshold) key(r->keyboard,usages[2*i+(joy[i]>0)]);
        }
        return;
    }
    /* Both layouts share 24 opportunities/s and 20 ms taps. Each axis
     * has an independent accumulator and keeps its sampled direction. */
    r->key_phase+=dt*24;
    if (r->key_phase>=1000) {
        r->key_phase%=1000;
        r->sample_at=now;
        r->joy_taps=0;
        for (unsigned i=0;i<2;++i) {
            int32_t magnitude=joy[i]<0 ? -joy[i] : joy[i];
            if (magnitude>2047) magnitude=2047;
            if (!magnitude) r->key_accumulator[i]=0;
            r->key_accumulator[i]+=magnitude;
            if (r->key_accumulator[i]>=2047) {
                r->key_accumulator[i]-=2047;
                r->joy_taps|=(uint8_t)(1u<<(2*i+(joy[i]>0)));
            }
        }
    }
    if (now-r->sample_at<20) {
        for (unsigned d=0;d<4;++d) if (r->joy_taps&(1u<<d)) key(r->keyboard,usages[d]);
    }
}
void ew_profile_hid_update(ew_profile_hid_t *r, const ew_state_t *s, uint32_t now) {
    const uint32_t *p=ew_profile(ew_profile_slot); uint8_t devices=ew_mode_devices();
    if (!r->clock) r->velocity_at=now;
    uint32_t dt=r->clock ? now-r->at : 0; r->at=now; r->clock=true;
    if (dt>100) { dt=0; r->gesture_candidate=0; r->key_accumulator[0]=r->key_accumulator[1]=0; }
    uint16_t pressure=s->adc_valid && s->strain_ready ? ew_calibrated_pressure(s->strain_raw) : 0;
    if (!s->adc_valid || !s->strain_ready) r->pressure=false;
    else if (pressure>=p[EP_PRESSURE_THRESHOLD]) r->pressure=true;
    else if (pressure<=p[EP_PRESSURE_THRESHOLD]-p[EP_PRESSURE_HYST]) r->pressure=false;
    uint32_t inputs=(s->matrix_ghost ? 0u : s->buttons)|(s->scroll_pressed ? 1u<<16 : 0);
    if ((p[EP_PRESSURE_FLAGS]&4) && r->pressure) inputs|=1u<<17;
    uint32_t gesture=gestures(r,s,now,p);
    uint32_t gp=0; r->mouse_buttons=0; memset(r->keyboard,0,sizeof(r->keyboard));
    for (unsigned i=0;i<EW_ACTION_COUNT;++i) {
        uint32_t bit=1u<<i; const uint32_t *a=p+EP_ACTIONS+4*i;
        bool held=(inputs&bit)!=0;
        if ((gesture&bit) || (held && !(r->previous&bit) && a[2])) start_pulse(r,i,now,p);
        uint8_t needed=0;
        if (i>=18 && a[0]) needed|=1;
        if (i>=18 && a[3]) needed|=2;
        if (a[1] || a[2]) needed|=4;
        needed&=devices;
        if ((r->pulse_mask&bit) && ew_due(now,r->pulse_until[i]) && (r->pulse_ack[i]&needed)==needed) r->pulse_mask&=~bit;
        bool pulse=(r->pulse_mask&bit)!=0;
        if (held || (i>=18 && pulse)) { gp|=a[0]; r->mouse_buttons|=(uint8_t)a[3]; }
        if (a[2] ? pulse : held || (i>=18 && pulse)) { key(r->keyboard,a[1]); r->keyboard[0]|=(uint8_t)a[2]; }
    }
    r->previous=inputs;
    int32_t joy[2]={0,0};
    if (s->adc_valid) { joy[0]=2047-(int32_t)ew_calibrated_axis(1,s->adc[1]); joy[1]=2047-(int32_t)ew_calibrated_axis(0,s->adc[0]); }
    int32_t left_stick[2]={joy[0]+2048,joy[1]+2048};
    if ((devices&EW_DEVICE_KEYBOARD) && s->adc_valid) {
        for (unsigned i=0;i<2;++i) if (joy[i]>=-8 && joy[i]<=8) joy[i]=0;
        joystick_keys(r,p,joy,now,dt);
    } else {
        r->key_accumulator[0]=r->key_accumulator[1]=0;
        r->joy_taps=0;
    }
    bool optical_was_valid=r->raw.optical;
    ew_hid_motion_update(&r->raw,s);
    int64_t dx=r->raw.pending_x, dy=r->raw.pending_y;
    r->raw.pending_x=r->raw.pending_y=0;
    if (!s->paw_valid) {
        r->stick[0]=r->stick[1]=0; r->mouse_fraction[0]=r->mouse_fraction[1]=0;
        r->velocity[0]=r->velocity[1]=r->wheel_fraction=0;
        if (optical_was_valid) r->mouse.pending_x=r->mouse.pending_y=0;
    }
    if (p[EP_BALL_MODE]==3) {
        r->velocity[0]=bound(r->velocity[0]+dx,INT32_MAX); r->velocity[1]=bound(r->velocity[1]+dy,INT32_MAX);
        if ((uint32_t)(now-r->velocity_at)>=10) {
            r->velocity_at=now;
            if (r->velocity[0] || r->velocity[1]) {
                for (unsigned i=0;i<2;++i) r->stick[i]=(int32_t)bound(r->velocity[i]*p[EP_STICK_GAIN],2047)*1000;
                r->raw.stick_at=now;
            }
            r->velocity[0]=r->velocity[1]=0;
        }
        if ((uint32_t)(now-r->raw.stick_at)>=p[EP_RELAX_MS]) r->stick[0]=r->stick[1]=0;
    } else if (p[EP_BALL_MODE]) {
        if (p[EP_BALL_MODE]==2) for (unsigned i=0;i<2;++i)
        {
            r->stick[i]-=(int32_t)((int64_t)r->stick[i]*dt/(p[EP_RELAX_MS]+dt));
            if (r->stick[i]>-1000 && r->stick[i]<1000) r->stick[i]=0;
        }
        r->stick[0]=(int32_t)bound((int64_t)r->stick[0]+dx*p[EP_STICK_GAIN]*1000,2047000);
        r->stick[1]=(int32_t)bound((int64_t)r->stick[1]+dy*p[EP_STICK_GAIN]*1000,2047000);
        uint32_t radius=root((uint64_t)((int64_t)r->stick[0]*r->stick[0]+(int64_t)r->stick[1]*r->stick[1]));
        if (radius>2047000) for (unsigned i=0;i<2;++i) r->stick[i]=(int32_t)((int64_t)r->stick[i]*2047000/radius);
    } else r->stick[0]=r->stick[1]=0;
    uint32_t gain=p[EP_MOUSE_GAIN]*1000;
    if (p[EP_PRESSURE_FLAGS]&2) gain=p[EP_MOUSE_GAIN]*(1000-pressure*(1000-p[EP_PRESSURE_MIN_GAIN])/4095);
    if ((p[EP_PRESSURE_FLAGS]&1) && r->pressure) { r->wheel_fraction-=dy*1000; dy=0; }
    int64_t d[2]={dx,dy};
    for (unsigned i=0;i<2;++i) {
        r->mouse_fraction[i]+=d[i]*gain;
        int64_t value=r->mouse_fraction[i]/1000000; r->mouse_fraction[i]%=1000000;
        if (i) r->mouse.pending_y=bound(r->mouse.pending_y+value,INT32_MAX);
        else r->mouse.pending_x=bound(r->mouse.pending_x+value,INT32_MAX);
    }
    r->mouse.pending_wheel=(int32_t)bound((int64_t)r->mouse.pending_wheel+r->raw.pending_wheel+r->wheel_fraction/(p[EP_SCROLL_DIVISOR]*1000),32767);
    r->wheel_fraction%=p[EP_SCROLL_DIVISOR]*1000; r->raw.pending_wheel=0;
    /* Reuse stationary bias estimation; calibration is performed even in
     * always-on mode, before its first aiming output. */
    ew_state_t gyro_input=*s;
    bool gyro_enabled=p[EP_GYRO_MODE]==1 || (p[EP_GYRO_MODE]==2 && (inputs&(1u<<p[EP_GYRO_BUTTON])));
    gyro_input.buttons=gyro_enabled && r->gyro.gyro_samples>=64 ? 1u<<10 : 0;
    ew_hid_gyro_mouse_gain(&r->gyro,&gyro_input,now,p[EP_GYRO_GAIN]);
    if (gyro_enabled) {
        r->mouse.pending_x=bound(r->mouse.pending_x+r->gyro.pending_x,INT32_MAX);
        r->mouse.pending_y=bound(r->mouse.pending_y+r->gyro.pending_y,INT32_MAX);
    }
    r->gyro.pending_x=r->gyro.pending_y=0;
    memset(r->gamepad,0,sizeof(r->gamepad));
    r->gamepad[0]=(uint8_t)gp; r->gamepad[1]=(uint8_t)(gp>>8); r->gamepad[2]=(uint8_t)((gp>>16)&7);
    int x=((gp>>21)&1)-((gp>>23)&1), y=((gp>>22)&1)-((gp>>20)&1);
    r->gamepad[3]=(uint8_t)(!x && !y ? 8 : !y ? (x>0 ? 2 : 6) : y<0 ? (x>0 ? 1 : x<0 ? 7 : 0) : (x>0 ? 3 : x<0 ? 5 : 4));
    for (unsigned i=0;i<7;++i) put16(r->gamepad+4+2*i,2048);
    for (unsigned i=0;i<4;++i) {
        int32_t value=i<2 ? left_stick[i] : r->stick[i-2]/1000+2048;
        unsigned bits=(gp>>(24+2*i))&3;
        if (bits) value=bits==3 ? 2048 : bits==1 ? 0 : 4095;
        put16(r->gamepad+4+2*i,(uint16_t)value);
    }
    if (s->adc_valid) for (unsigned i=2;i<4;++i) put16(r->gamepad+8+2*i,ew_calibrated_axis(i,s->adc[i]));
    /* Magnetic wheel is mouse-only in profile schema 1. Slider remains neutral. */
    if (!(devices&2)) { ew_hid_motion_reset(&r->mouse); r->mouse_fraction[0]=r->mouse_fraction[1]=r->wheel_fraction=0; }
}
unsigned ew_profile_hid_report(const ew_profile_hid_t *r, unsigned id, uint8_t *out) {
    if (!id || id>3 || !(ew_mode_devices()&(1u<<(id-1)))) return 0;
    if (id==1) { memcpy(out,r->gamepad,EW_GAMEPAD_SIZE); return EW_GAMEPAD_SIZE; }
    if (id==3) {
        memset(out,0,EW_KEYBOARD_SIZE); out[0]=r->keyboard[0]; unsigned n=0;
        for (unsigned usage=4;usage<224;++usage) if (r->keyboard[1+usage/8]&(1u<<(usage%8))) {
            if (n==6) { memset(out+2,1,6); break; }
            out[2+n++]=(uint8_t)usage;
        }
        return EW_KEYBOARD_SIZE;
    }
    ew_state_t empty={0}; ew_hid_mouse(&r->mouse,&empty,out); out[0]=r->mouse_buttons; return EW_MOUSE_SIZE;
}
void ew_profile_hid_sent(ew_profile_hid_t *r, unsigned id, const uint8_t *report) {
    if (id==2) ew_hid_mouse_sent(&r->mouse,report);
    const uint32_t *p=ew_profile(ew_profile_slot);
    for (unsigned i=0;i<EW_ACTION_COUNT;++i) if (r->pulse_mask&(1u<<i)) {
        uint8_t mask=(uint8_t)(1u<<(id-1)); const uint32_t *a=p+EP_ACTIONS+4*i;
        bool relevant=(id==3 && (a[1] || a[2])) || (i>=18 && ((id==1 && a[0]) || (id==2 && a[3])));
        if (relevant && !(r->pulse_ack[i]&mask)) r->pulse_until[i]=r->at+p[EP_PULSE_MS];
        r->pulse_ack[i]|=mask;
    }
}
