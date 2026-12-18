#include "ew_features.h"
#include "ew_mode.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static void sleep_tests(void) {
    ew_activity_t a={0};
    ew_state_t s={0};
    s.adc_valid=s.imu_valid=s.paw_valid=s.scroll_valid=true;
    uint32_t start=UINT32_MAX-40000;
    /* Exercise an entire 90 s timeout across tick wrap. Even extreme input
     * excursions, a displaced stick and isolated gyro spikes cannot restart it. */
    for (unsigned ms=0;ms<=90000;ms+=10) {
        s.imu_sample_ms=start+ms;
        s.gyro[0]=(ms%1000==0) ? 2000 : -120;
        s.accel[1]=(ms%20) ? 16000 : -16000;
        s.scroll_angle=(ms%20) ? 13765 : 14021;
        s.adc[0]=4000; s.adc[2]=(ms%20) ? 4095 : 0;
        s.strain_raw=s.adc[2]; s.x_total++; s.y_total--;
        assert(ew_sleep_due(&a,&s,start+ms,90,false)==(ms==90000));
        assert(s.idle_ms==ms);
    }
    uint32_t now=start+90000;
    assert(!ew_sleep_due(&a,&s,now,90,true));  /* physical USB */
    assert(!ew_sleep_due(&a,&s,now,0,false));  /* disabled */
    s.ir_busy=true; assert(!ew_sleep_due(&a,&s,now,90,false)); s.ir_busy=false;
    assert(ew_sleep_due(&a,&s,now+1,90,false)); /* same gyro reading */
    s.buttons=1; assert(!ew_sleep_due(&a,&s,now+2,90,false) && !s.idle_ms);
    assert(!ew_sleep_due(&a,&s,now+90002,90,false) && !s.idle_ms);
    s.buttons=0; s.scroll_pressed=true;
    assert(!ew_sleep_due(&a,&s,now+180002,90,false) && !s.idle_ms);
    s.scroll_pressed=false; now+=180002;
    for (unsigned i=0;i<3;++i) {
        memset(s.gyro,0,sizeof(s.gyro));
        s.gyro[i]=i==1 ? -656 : 656;
        s.imu_sample_ms=now+100;
        assert(!ew_sleep_due(&a,&s,now+100,1,false) && s.idle_ms==100);
        assert(!ew_sleep_due(&a,&s,now+105,1,false) && s.idle_ms==105);
        s.imu_sample_ms=now+110;
        assert(!ew_sleep_due(&a,&s,now+110,1,false) && !s.idle_ms);
        now+=110;
    }
    s.imu_valid=false;
    assert(ew_sleep_due(&a,&s,now+1000,1,false)); /* stale moving sample */
    s.timer.remaining_ms=15;
    assert(!ew_sleep_due(&a,&s,now+1100,1,false));
    s.timer.remaining_ms=0; s.feedback_active=true;
    assert(!ew_sleep_due(&a,&s,now+3100,1,false)); /* alarm gap */
    s.feedback_active=false;
    assert(!ew_sleep_due(&a,&s,now+4099,1,false));
    assert(ew_sleep_due(&a,&s,now+4100,1,false));
    a.initialized=false;
    assert(!ew_sleep_due(&a,&s,now+4101,1,false) && !s.idle_ms); /* wake */
}
static void charger_tests(void) {
    uint32_t start=UINT32_MAX-400;
    ew_charger_t c={0};
    ew_usb_sample_t usb={0};
    usb.mounted=true;
    ew_charger_update(&c,0,usb);
    assert(!c.configured && !c.charge && !c.ilim);
    /* All combinations of the two test results and proprietary port flag.
     * Repeat detach at every stage, including across tick wrap. */
    for (unsigned flags=0;flags<8;++flags) {
        for (unsigned end=0;end<=5;++end) {
            usb=(ew_usb_sample_t){.present=true,.primary=(flags&1)!=0,
                .secondary=(flags&2)!=0,.proprietary=(flags&4)!=0};
            bool candidate=usb.primary && !usb.proprietary;
            for (unsigned ms=0;ms<=end*100;++ms) {
                ew_charger_update(&c,start+ms,usb);
                assert(c.present && !c.configured && c.charge==(ms>=150));
                assert(c.ilim==(flags==3 && ms==500));
                if (ms<350) assert(c.port==EW_PORT_SETTLE);
                else if (ms<400) assert(c.port==EW_PORT_PRIMARY);
                else if (!candidate) assert(c.port==EW_PORT_DATA);
                else if (ms<450) assert(c.port==EW_PORT_GAP);
                else if (ms<500) assert(c.port==EW_PORT_SECONDARY);
                else assert(c.port==(usb.secondary ? EW_PORT_DEDICATED : EW_PORT_DATA));
            }
            if (end==5) {
                ew_charger_update(&c,start+60000,usb);
                assert(c.ilim==(flags==3));
                usb.connected=true;
                ew_charger_update(&c,start+60001,usb);
                assert(!c.ilim && !c.configured && c.charge);
                usb.mounted=true;
                ew_charger_update(&c,start+60002,usb);
                assert(c.configured && !c.ilim && c.charge);
                usb.suspended=true;
                ew_charger_update(&c,start+60003,usb);
                assert(!c.charge && !c.configured && !c.ilim);
                usb.suspended=false;
                ew_charger_update(&c,start+60004,usb);
                assert(c.configured && c.charge && !c.ilim);
            }
            usb.present=false;
            ew_charger_update(&c,start+60005,usb);
            assert(!c.present && !c.configured && !c.charge && !c.ilim && c.port==EW_PORT_OFF);
        }
    }
    usb=(ew_usb_sample_t){.present=true,.primary=true,.secondary=true};
    ew_charger_update(&c,0,usb);
    ew_charger_update(&c,350,usb);
    ew_charger_update(&c,400,usb);
    ew_charger_update(&c,450,usb);
    ew_charger_update(&c,1000,usb);
    assert(c.port==EW_PORT_DATA && c.charge && !c.ilim);
}
static void battery_tests(void) {
    ew_battery_t b={0};
    uint32_t start=UINT32_MAX-400;
    assert(ew_battery_sample(&b,start,3600)==3600);
    assert(ew_battery_sample(&b,start+10,4000)==3800);
    for (unsigned i=2;i<1500;++i) ew_battery_sample(&b,start+10*i,3800);
    assert(ew_battery_sample(&b,start+15000,4200)==3800);
    for (unsigned i=1501;i<3000;++i) ew_battery_sample(&b,start+10*i,4200);
    assert(ew_battery_sample(&b,start+30000,4200)==4200);
    assert(ew_battery_sample(&b,start+50000,3100)==3100);
    uint32_t colors[8]={0};
    ew_state_t s={0}; s.battery_valid=true; s.pgood_n=1; s.battery_mv=3400;
    ew_battery_colors(colors,0,&s); assert(colors[0]==0x804000 && !colors[7]);
    s.battery_mv=3200;
    ew_battery_colors(colors,250,&s); assert(!colors[0]);
    ew_battery_colors(colors,500,&s); assert(colors[0]==0x800000);
    s.pgood_n=0; s.charging=true; s.usb_active=true;
    ew_battery_colors(colors,500,&s); assert(!colors[0] && colors[4]==0x800000 && colors[7]==0x800000);
    assert(!colors[3]);
    s.en2=1; ew_battery_colors(colors,500,&s); assert(colors[3]==0x004040);
    s.en2=0; ew_battery_colors(colors,500,&s); assert(!colors[3]);
    s.battery_percent=60;
    ew_battery_colors(colors,500,&s); assert(colors[4]==0x008000 && colors[5]==0x008000 && colors[6]==0x804000);
    s.battery_percent=100;
    ew_battery_colors(colors,500,&s); assert(colors[7]==0x008000);
    s.charging=false; colors[7]=0x123456;
    ew_battery_colors(colors,500,&s); assert(colors[7]==0x123456);
}
static void timer_tests(void) {
    ew_timer_t t={0};
    uint16_t up=EW_BUTTON_FUNCTION|EW_BUTTON_UP, down=EW_BUTTON_FUNCTION|EW_BUTTON_DOWN;
    uint32_t start=UINT32_MAX-700;
    ew_timer_update(&t,up,true,start); assert(!t.editing);
    ew_timer_update(&t,up,false,start); assert(t.editing && t.remaining_ms==15000 && t.consumed==up);
    ew_timer_update(&t,up,false,start+499); assert(t.remaining_ms==15000);
    ew_timer_update(&t,up,false,start+500); ew_timer_update(&t,up,false,start+600);
    assert(t.remaining_ms==45000);
    ew_timer_update(&t,down,false,start+610); assert(t.remaining_ms==30000);
    ew_timer_update(&t,EW_BUTTON_FUNCTION,false,start+620); assert(t.editing);
    ew_timer_update(&t,down,false,start+630); assert(t.editing && t.remaining_ms==15000);
    ew_timer_update(&t,EW_BUTTON_DOWN,false,start+650);
    assert(!t.editing && t.total_ms==15000 && t.consumed==EW_BUTTON_DOWN);
    assert(!ew_timer_update(&t,0,false,start+15649) && !t.consumed && t.remaining_ms==1);
    assert(ew_timer_update(&t,0,false,start+15650));
    assert(!ew_timer_update(&t,0,false,start+16000) && !t.remaining_ms);
    ew_timer_update(&t,up,false,17000); ew_timer_update(&t,0,false,17010);
    ew_timer_update(&t,down,false,17500); ew_timer_update(&t,0,false,17510);
    assert(!t.total_ms && !t.remaining_ms && !t.editing);
    ew_motors_t m={0};
    ew_motor_feedback(&m,start,true);
    for (unsigned i=0;i<2250;++i) {
        assert(ew_motor_feedback_tick(&m,start+i,false));
        ew_motor_tick(&m,start+i,true,false);
        assert(m.duty[0]==(i%500<250 ? 100 : 0) && m.duty[1]==m.duty[0]);
    }
    assert(!ew_motor_feedback_tick(&m,start+2250,false) && !m.duty[0] && !m.duty[1]);
    ew_motor_feedback(&m,0,false); assert(ew_motor_feedback_tick(&m,249,false) && m.duty[0] && m.duty[1]);
    assert(!ew_motor_feedback_tick(&m,250,false) && !m.duty[1]);
    ew_motor_feedback(&m,0,true); assert(!ew_motor_feedback_tick(&m,1,true));
    assert(!ew_motor_feedback_tick(&m,500,false));
    ew_motor_feedback(&m,0,true); ew_motor_stop(&m); assert(!ew_motor_feedback_tick(&m,500,false));
}
static unsigned lit(const uint8_t *f,unsigned w,unsigned top,unsigned end) {
    unsigned n=0;
    for (unsigned y=top;y<end;++y) for (unsigned x=0;x<w;++x)
        n+=(f[128*(x/8)+127-y]>>(x%8))&1;
    return n;
}
static void display_tests(void) {
    for (unsigned w=32;w<=64;w+=32) {
        uint8_t f[1024],g[1024]; ew_state_t s={0};
        s.battery_valid=true; s.battery_percent=100; s.ble_state=2;
        ew_oled_render(f,w,&s,true,0);
        assert(lit(f,w,0,22) && lit(f,w,22,42) && lit(f,w,43,84) && !lit(f,w,85,128));
        for(unsigned i=w*16;i<1024;++i) assert(!f[i]);
        ew_oled_render(g,w,&s,true,500); assert(!lit(g,w,43,84));
        s.charging=true; ew_oled_render(g,w,&s,true,0);
        assert(memcmp(f,g,1024));
        s.ble_state=3; s.ble_encrypted=true; ew_oled_render(f,w,&s,true,500);
        assert(lit(f,w,43,84) && memcmp(f,g,1024));
        ew_oled_render(g,w,&s,false,0); s.usb_active=true; ew_oled_render(f,w,&s,false,0);
        assert(memcmp(f,g,1024));
        s.timer.total_ms=s.timer.remaining_ms=60000; ew_oled_render(f,w,&s,false,0);
        s.timer.remaining_ms=30000; ew_oled_render(g,w,&s,false,0);
        assert(lit(f,w,85,128)>lit(g,w,85,128) && lit(g,w,85,128)>0);
        s.timer.editing=true; ew_oled_render(f,w,&s,false,0);
        assert(lit(f,w,0,42) && lit(f,w,43,84) && lit(f,w,85,128));
    }
}
int main(void) {
    ew_settings_load(NULL);
    uint32_t *w=ew_settings_live.word; unsigned bad;
    assert(EW_SETTINGS_WORDS==992 && ew_settings_validate(&ew_settings_live,&bad));
    w[EG_BAT_CRITICAL]=w[EG_BAT_LOW]; assert(!ew_settings_validate(&ew_settings_live,&bad)); w[EG_BAT_CRITICAL]=3300;
    w[EG_OLED]=4; assert(!ew_settings_validate(&ew_settings_live,&bad)); w[EG_HEIGHT]=32; assert(ew_settings_validate(&ew_settings_live,&bad));
    w[EG_SLEEP_SECONDS]=86401; assert(!ew_settings_validate(&ew_settings_live,&bad)); w[EG_SLEEP_SECONDS]=90;
    w[EG_MOTOR_CAP]=101; assert(!ew_settings_validate(&ew_settings_live,&bad)); w[EG_MOTOR_CAP]=50;
    assert(ew_motor_scaled(100,50)==50 && ew_motor_scaled(10,50)==5 && !ew_motor_scaled(100,0));
    assert(ew_motor_scaled(255,255)==100);
    charger_tests();
    battery_tests();
    timer_tests();
    display_tests();
    uint16_t pulses[68]; uint32_t *ir=w+EG_IR;
    assert(ew_ir_encode(ir,pulses)==67 && pulses[0]==4500 && pulses[1]==4500);
    uint32_t decoded=0;
    for(unsigned i=0;i<32;++i) { assert(pulses[2+2*i]==560); decoded=(decoded<<1)|(pulses[3+2*i]==1690); }
    assert(decoded==0xE0E040BF && pulses[66]==560);
    ir[EI_PROTOCOL]=2; assert(ew_ir_encode(ir,pulses)==67 && pulses[0]==9000);
    ir[EI_PROTOCOL]=3; ir[EI_LENGTH]=3; ir[EI_PULSES]=900; ir[EI_PULSES+1]=450; ir[EI_PULSES+2]=560;
    assert(ew_settings_validate(&ew_settings_live,&bad)); assert(ew_ir_encode(ir,pulses)==3 && pulses[1]==450);
    ir[EI_LENGTH]=2; assert(!ew_settings_validate(&ew_settings_live,&bad)); ir[EI_LENGTH]=3;
    ir[EI_PULSES+3]=1; assert(!ew_settings_validate(&ew_settings_live,&bad)); ir[EI_PULSES+3]=0;
    ew_mode_latch(0,false); assert(!ew_mode_buttons(EW_BUTTON_FUNCTION|(1u<<3)));
    assert(ew_mode_buttons(EW_BUTTON_FUNCTION|(1u<<7))==(EW_BUTTON_FUNCTION|(1u<<7))); /* Disabled second IR slot. */
    sleep_tests();
    puts("Sleep activity, battery LEDs, motor cap, OLED frame, IR timings and settings validation passed"); return 0;
}
