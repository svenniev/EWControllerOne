#include "ew_features.h"
#include <string.h>

/* The module is installed with column 127 at the top. Draw in upright
 * portrait coordinates, then map to SSD1306 page bytes at the last step. */
typedef struct { uint8_t *pixels; int width; } canvas_t;
static void dot(canvas_t c,int x,int y,bool on) {
    if (x<0 || x>=c.width || y<0 || y>=128) return;
    uint8_t *p=&c.pixels[(x/8)*128+127-y];
    uint8_t bit=(uint8_t)(1u<<(x%8));
    if (on) *p|=bit; else *p&=(uint8_t)~bit;
}
static void rect(canvas_t c,int x,int y,int w,int h,bool on) {
    for (int j=0;j<h;++j) for (int i=0;i<w;++i) dot(c,x+i,y+j,on);
}
static int magnitude(int n) { return n<0 ? -n : n; }
static void line(canvas_t c,int x,int y,int end_x,int end_y,bool on) {
    int dx=magnitude(end_x-x), dy=-magnitude(end_y-y), error=dx+dy;
    int sx=x<end_x ? 1 : -1, sy=y<end_y ? 1 : -1;
    for (;;) {
        dot(c,x,y,on);
        if (x==end_x && y==end_y) return;
        int e=2*error;
        if (e>=dy) { error+=dy; x+=sx; }
        if (e<=dx) { error+=dx; y+=sy; }
    }
}
static void digit(canvas_t c,int x,int y,unsigned n,int scale) {
    static const uint16_t font[]={0x7B6F,0x2492,0x73E7,0x73CF,0x5BC9,0x79CF,0x79EF,0x7249,0x7BEF,0x7BCF};
    for (int j=0;j<5;++j) for (int i=0;i<3;++i)
        if (font[n]&(1u<<(14-j*3-i))) rect(c,x+i*scale,y+j*scale,scale,scale,true);
}
static void battery(canvas_t c,unsigned percent,bool charging,bool valid) {
    int x=c.width/2-14;
    if (percent>100) percent=100;
    rect(c,x,4,25,16,true); rect(c,x+2,6,21,12,false);
    rect(c,x+25,9,3,6,true);
    if (valid) rect(c,x+3,7,(int)(19*percent/100),10,true);
    if (charging) {
        /* Dark outline keeps the lightning bolt visible across the fill edge. */
        static const uint8_t bolt[]={0x06,0x0C,0x1C,0x38,0x78,0xFE,0x3E,0x1C,0x38,0x30,0x60};
        for (int pass=0;pass<2;++pass) for (int j=0;j<11;++j) for (int i=0;i<8;++i)
            if (bolt[j]&(128u>>i)) {
                if (!pass) rect(c,x+8+i,6+j,3,3,false);
                else dot(c,x+9+i,7+j,true);
            }
    }
    if (!valid) { rect(c,c.width/2-7,29,6,2,true); rect(c,c.width/2+1,29,6,2,true); return; }
    int digits=percent==100 ? 3 : percent>=10 ? 2 : 1;
    x=(c.width-(8*digits+7))/2;
    for (unsigned divisor=digits==3 ? 100 : digits==2 ? 10 : 1;divisor;divisor/=10,x+=8)
        digit(c,x,25,(percent/divisor)%10,2);
    rect(c,x,25,2,2,true); rect(c,x+5,33,2,2,true); line(c,x+6,25,x,34,true);
}
static void transport(canvas_t c,bool ble,bool connected,bool blink) {
    int x=c.width/2;
    if (blink) return;
    if (ble) {
        line(c,x,49,x,77,true);
        line(c,x,49,x+9,57,true); line(c,x+9,57,x-9,70,true);
        line(c,x,77,x+9,69,true); line(c,x+9,69,x-9,56,true);
    } else {
        line(c,x,50,x,74,true);
        for (int i=0;i<5;++i) rect(c,x-i,49+i,2*i+1,1,true);
        line(c,x,67,x+8,61,true); line(c,x+8,61,x+8,57,true);
        rect(c,x+6,54,5,5,true);
        line(c,x,71,x-8,65,true); line(c,x-8,65,x-8,61,true);
        rect(c,x-10,59,5,3,true); rect(c,x-9,58,3,5,true);
        rect(c,x-3,73,7,5,true); rect(c,x-2,72,5,7,true);
    }
    if (!connected) {
        for (int d=-2;d<=2;++d) line(c,x-13,50+d,x+12,75+d,false);
        for (int d=0;d<2;++d) line(c,x-13,50+d,x+12,75+d,true);
    }
}
/* Angle in 1024ths of a turn clockwise from 12 o'clock. Approximate
 * atan in the first octant and reflect it, avoiding floating point/libm. */
static unsigned phase(int x,int y) {
    unsigned a=(unsigned)magnitude(x), b=(unsigned)magnitude(y);
    unsigned ratio=256*(a<b ? a : b)/(a>b ? a : b);
    unsigned angle=ratio*(128+44*(256-ratio)/256)/256;
    if (a>b) angle=256-angle;
    if (y>0) angle=512-angle;
    return x<0 ? 1024-angle : angle;
}
static void ring(canvas_t c,const ew_timer_t *timer) {
    if (!timer->remaining_ms || !timer->total_ms) return;
    unsigned left=(unsigned)(((uint64_t)timer->remaining_ms*1024+timer->total_ms-1)/timer->total_ms);
    for (int y=-15;y<=15;++y) for (int x=-15;x<=15;++x) {
        int r=x*x+y*y;
        if (r<91 || r>240) continue;
        if (r<=110 || r>=211 || phase(x,y)<left) dot(c,c.width/2+x,106+y,true);
    }
}
void ew_oled_render(uint8_t pixels[1024],unsigned height,const ew_state_t *s,bool ble,uint32_t now) {
    memset(pixels,0,1024);
    if (height!=32 && height!=64) return;
    canvas_t c={pixels,(int)height};
    if (s->timer.editing) {
        unsigned seconds=(s->timer.remaining_ms+999)/1000;
        unsigned fields[]={seconds/3600,seconds/60%60,seconds%60};
        /* Five-column unit labels H, M and S below each two-digit field. */
        static const uint8_t units[][5]={{31,4,4,4,31},{31,2,4,2,31},{23,21,21,21,29}};
        for (int i=0;i<3;++i) {
            int y=5+43*i, x=c.width/2;
            digit(c,x-14,y,fields[i]/10,4); digit(c,x+2,y,fields[i]%10,4);
            for (int j=0;j<5;++j) for (int k=0;k<5;++k)
                if (units[i][j]&(1u<<k)) dot(c,x-2+j,y+24+k,true);
        }
        return;
    }
    battery(c,s->battery_percent,s->charging,s->battery_valid);
    bool connected=ble ? s->ble_state==3 && s->ble_encrypted : s->usb_active;
    bool connecting=ble && (s->ble_state==1 || s->ble_state==2 || (s->ble_state==3 && !connected));
    transport(c,ble,connected,connecting && (now/500)%2);
    ring(c,&s->timer);
}
