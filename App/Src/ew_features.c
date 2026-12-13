#include "ew_features.h"
#include <string.h>
static unsigned difference(int a, int b) { return (unsigned)(a>b ? a-b : b-a); }
void ew_activity_update(ew_activity_t *a, const ew_state_t *s, uint32_t now) {
    if (!a->initialized) { a->sample=*s; a->last=now; a->initialized=true; }
    if (!ew_due(now,a->next)) return;
    a->next=now+20; bool active=s->buttons || s->scroll_pressed || s->matrix_ghost;
    if (s->adc_valid) {
        for (unsigned i=0;i<4;++i) {
            if (difference(s->adc[i],a->sample.adc[i])>=32) { active=true; a->sample.adc[i]=s->adc[i]; }
            if (i<2 && difference(ew_calibrated_axis(i,s->adc[i]),2048)>384) active=true;
        }
        if (difference(s->strain_raw,a->sample.strain_raw)>=64) { active=true; a->sample.strain_raw=s->strain_raw; }
    }
    if (s->imu_valid) for (unsigned i=0;i<3;++i) {
        if (difference(s->gyro[i],0)>655 || difference(s->accel[i],a->sample.accel[i])>800) {
            active=true; a->sample.accel[i]=s->accel[i];
        }
    }
    if (s->paw_valid && (s->x_total!=a->sample.x_total || s->y_total!=a->sample.y_total)) active=true;
    a->sample.x_total=s->x_total; a->sample.y_total=s->y_total;
    if (s->scroll_valid) {
        unsigned d=(s->scroll_angle-a->sample.scroll_angle)&16383u; if (d>8192) d=16384-d;
        if (d>=64) { active=true; a->sample.scroll_angle=s->scroll_angle; }
    }
    if (active) a->last=now;
}
void ew_battery_colors(uint32_t rgb[8], uint32_t now, uint16_t mv, bool valid, bool usb, bool charging, bool usb_hid) {
    if (!valid) return;
    if (!usb && mv<ew_settings_live.word[EG_BAT_LOW]) {
        memset(rgb,0,8*sizeof(*rgb));
        if ((now%500)<250) rgb[0]=mv<ew_settings_live.word[EG_BAT_CRITICAL] ? 0x800000 : 0x804000;
    } else if (usb && charging && !usb_hid) {
        memset(rgb,0,8*sizeof(*rgb)); unsigned level=ew_battery_percent(mv)*12u/100u;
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
static void pixel(uint8_t *b, unsigned h, unsigned x, unsigned y) {
    if (x<128 && y<h) b[(y/8)*128+x]|=(uint8_t)(1u<<(y%8));
}
static void box(uint8_t *b,unsigned h,unsigned x,unsigned y,unsigned w,unsigned tall,bool fill) {
    for(unsigned j=0;j<tall;++j) for(unsigned i=0;i<w;++i)
        if(fill || !i || !j || i==w-1 || j==tall-1) pixel(b,h,x+i,y+j);
}
void ew_oled_render(uint8_t b[1024], unsigned h, unsigned percent) {
    memset(b,0,1024); if (h!=32 && h!=64) return; if (percent>100) percent=100;
    unsigned y=(h-20)/2; box(b,h,10,y,40,20,false); box(b,h,50,y+6,4,8,true);
    box(b,h,13,y+3,34*percent/100,14,true);
    static const uint16_t digit[]={0x7B6F,0x2492,0x73E7,0x73CF,0x5BC9,0x79CF,0x79EF,0x7249,0x7BEF,0x7BCF};
    unsigned chars[3]={percent/100,(percent/10)%10,percent%10}; unsigned start=percent>=100 ? 0 : percent>=10 ? 1 : 2;
    unsigned x=62;
    for(unsigned d=start;d<3;++d,x+=10) for(unsigned row=0;row<5;++row) for(unsigned col=0;col<3;++col)
        if(digit[chars[d]]&(1u<<(14-row*3-col))) box(b,h,x+col*2,y+5+row*2,2,2,true);
    box(b,h,x,y+5,3,3,false); box(b,h,x+7,y+12,3,3,false);
    for(unsigned i=0;i<10;++i) pixel(b,h,x+9-i,y+5+i);
}
