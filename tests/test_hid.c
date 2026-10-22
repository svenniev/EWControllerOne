#include "ew_hid.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int32_t get16(const uint8_t *p) {
    uint32_t n=p[0]|((uint32_t)p[1]<<8);
    return n>32767 ? (int32_t)n-65536 : (int32_t)n;
}
static void descriptor(bool mouse) {
    uint16_t length; const uint8_t *map=ew_hid_descriptor(mouse,&length);
    unsigned bits[3]={0}, id=0, size=0, count=0, depth=0;
    for (unsigned i=0;i<length;) {
        unsigned tag=map[i++], n=tag&3, value=0;
        if (n==3) n=4;
        assert(i+n<=length);
        for (unsigned b=0;b<n;++b) value|=(unsigned)map[i++]<<(8*b);
        switch(tag&0xFC) {
        case 0x84: id=value; assert(id==1 || id==2); break;
        case 0x74: size=value; break;
        case 0x94: count=value; break;
        case 0x80: bits[id]+=size*count; break;
        case 0xA0: ++depth; break;
        case 0xC0: assert(depth); --depth; break;
        default: break;
        }
    }
    assert(depth==0 && bits[1]==8*EW_GAMEPAD_SIZE && bits[2]==(mouse ? 8u*EW_MOUSE_SIZE : 0u));
}
int main(void) {
    descriptor(true); descriptor(false);
    ew_state_t s={0}; uint8_t g[EW_GAMEPAD_SIZE],r[EW_MOUSE_SIZE];
    s.buttons=0xA581; s.adc_valid=true;
    s.adc[0]=0; s.adc[1]=2048; s.adc[2]=4095; s.adc[3]=65535;
    ew_hid_gamepad(&s,g);
    assert(g[0]==0x81 && g[1]==0xA5);
    assert(get16(g+4)==0 && get16(g+6)==2048 && get16(g+8)==2048 && get16(g+10)==2048 && get16(g+12)==4095 && get16(g+14)==4095);
    s.adc_valid=false; ew_hid_gamepad(&s,g); assert(get16(g+4)==2048);
    ew_hid_motion_t m; ew_hid_motion_reset(&m);
    s.paw_valid=s.scroll_valid=true; s.x_total=UINT32_MAX-2; s.y_total=5; s.scroll_angle=16300;
    ew_hid_motion_update(&m,&s); assert(m.pending_x==0);
    s.x_total=4; s.y_total=UINT32_MAX-2; s.scroll_angle=428;
    s.buttons=(1<<3)|(1<<7); s.scroll_pressed=true;
    ew_hid_motion_update(&m,&s); ew_hid_mouse(&m,&s,r);
    assert(r[0]==7 && get16(r+1)==7 && get16(r+3)==-8 && r[5]==1);
    uint8_t retry[EW_MOUSE_SIZE]; ew_hid_mouse(&m,&s,retry);
    assert(!memcmp(r,retry,sizeof(r))); /* Failed enqueue must retain movement. */
    ew_hid_mouse_sent(&m,r); assert(!m.pending_x && !m.pending_y && !m.pending_wheel);
    s.x_total+=70000; ew_hid_motion_update(&m,&s);
    ew_hid_mouse(&m,&s,r); assert(get16(r+1)==32767);
    ew_hid_mouse_sent(&m,r); assert(m.pending_x==37233);
    s.paw_valid=false; s.scroll_valid=false; ew_hid_motion_update(&m,&s);
    assert(!m.pending_x && !m.pending_wheel);
    s.paw_valid=true; s.x_total+=1000; ew_hid_motion_update(&m,&s); assert(!m.pending_x);
    ew_hid_motion_reset(&m); s.x_total+=1000; ew_hid_motion_update(&m,&s); assert(!m.pending_x);
    s.buttons=0; s.scroll_pressed=true; ew_hid_gamepad(&s,g);
    assert(g[2]==1 && g[3]==8);
    const uint16_t directions[]={1,1|16,16,16|256,256,256|4096,4096,4096|1};
    for (unsigned i=0;i<8;++i) { s.buttons=directions[i]; ew_hid_gamepad(&s,g); assert(g[3]==i); }
    s.buttons=1|256|16|4096; ew_hid_gamepad(&s,g); assert(g[3]==8);
    ew_hid_motion_reset(&m); s.paw_valid=true; ew_hid_motion_update(&m,&s);
    s.x_total+=10; s.y_total-=100; ew_hid_motion_update(&m,&s);
    ew_hid_gamepad_stick(&m,&s,UINT32_MAX-20,g);
    assert(get16(g+8)==2368 && get16(g+10)==1 && m.pending_x==0);
    ew_hid_gamepad_stick(&m,&s,20,g); assert(get16(g+8)==2368);
    ew_hid_gamepad_stick(&m,&s,40,g); assert(get16(g+8)==2048 && get16(g+10)==2048);
    m.pending_x=100; ew_hid_gamepad_stick(&m,&s,50,g); assert(get16(g+8)==4095);
    s.paw_valid=false; ew_hid_gamepad_stick(&m,&s,51,g); assert(get16(g+8)==2048);
    puts("HID descriptor, axes, wrap, retry, clipping and reconnect tests passed");
    return 0;
}
