#include "ew_profiles.h"
#include "ew_profile_hid.h"
#include "ew_mode.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern uint8_t test_flash[2*EW_SETTINGS_BANK_SIZE];
extern int test_fail_after;
extern unsigned test_erases;
static uint8_t saved_flash[2*EW_SETTINGS_BANK_SIZE];
static uint32_t *profile(void) { return ew_settings_live.word+EW_CAL_WORDS; }
static uint16_t axis(const uint8_t *p) { return (uint16_t)(p[0]|((unsigned)p[1]<<8)); }
static bool key_down(const ew_profile_hid_t *r, unsigned k) { return (r->keyboard[1+k/8]&(1u<<(k%8)))!=0; }
static void descriptors(void) {
    for (uint8_t mask=1;mask<=7;++mask) {
        uint16_t length; const uint8_t *d=ew_hid_profile_descriptor(mask,&length);
        unsigned bits[4]={0}, size=0,count=0,id=0,depth=0;
        assert(length<256);
        for (unsigned offset=0;offset<length;) {
            uint8_t tag=d[offset++]; unsigned n=tag&3; if(n==3) n=4;
            assert(offset+n<=length); uint32_t v=0;
            for(unsigned i=0;i<n;++i) v|=(uint32_t)d[offset++]<<(8*i);
            switch(tag&0xFC) {
            case 0x84: id=v; assert(id>=1 && id<=3); break;
            case 0x74: size=v; break;
            case 0x94: count=v; break;
            case 0x80: bits[id]+=size*count; break;
            case 0xA0: ++depth; break;
            case 0xC0: assert(depth); --depth; break;
            default: break;
            }
        }
        assert(!depth && bits[1]==((mask&1) ? 144u : 0u) && bits[2]==((mask&2) ? 48u : 0u) && bits[3]==((mask&4) ? 64u : 0u));
    }
}
static void storage(void) {
    memset(test_flash,255,sizeof(test_flash)); ew_settings_load(&ew_settings_flash);
    assert(!ew_settings_persisted && ew_settings_validate(&ew_settings_live,NULL));
    assert(ew_crc32("123456789",9)==0xCBF43926);
    ew_settings_begin(); assert(!ew_settings_save(&ew_settings_flash,ew_settings_crc(&ew_settings_edit)^1));
    assert(test_erases==0);
    assert(ew_settings_save(&ew_settings_flash,ew_settings_crc(&ew_settings_edit)));
    assert(ew_settings_persisted && ew_settings_generation==1 && ew_ble_keys_persisted);
    memcpy(saved_flash,test_flash,sizeof(test_flash));
    /* Interrupt every erase/program/commit boundary, including torn words. */
    for (int failure=0;failure<520;++failure) {
        memcpy(test_flash,saved_flash,sizeof(test_flash)); test_fail_after=-1;
        ew_settings_load(&ew_settings_flash); ew_settings_begin();
        ew_settings_edit.word[EW_CAL_WORDS+EP_MOUSE_GAIN]=2000;
        test_fail_after=failure; bool committed=ew_settings_save(&ew_settings_flash,ew_settings_crc(&ew_settings_edit));
        test_fail_after=-1; ew_settings_load(&ew_settings_flash);
        assert(ew_settings_persisted && ew_ble_keys_ready && ew_ble_keys_persisted && ew_settings_validate(&ew_settings_live,NULL));
        assert(profile()[EP_MOUSE_GAIN]==(committed ? 2000u : 1000u));
    }
    ew_settings_begin(); unsigned old=test_erases;
    assert(ew_settings_save(&ew_settings_flash,ew_settings_crc(&ew_settings_edit))); assert(test_erases==old);
    ew_settings_begin(); ew_settings_edit.word[EW_CAL_WORDS+EP_MOUSE_GAIN]=3000;
    assert(ew_settings_save(&ew_settings_flash,ew_settings_crc(&ew_settings_edit)));
    assert(profile()[EP_MOUSE_GAIN]==2000); /* no live mutation before reset */
    ew_settings_load(&ew_settings_flash); assert(profile()[EP_MOUSE_GAIN]==3000);
    /* Corrupt latest bank data: use the intact previous record. */
    test_flash[24+EW_CAL_WORDS*4+EP_MOUSE_GAIN*4]^=1;
    ew_settings_load(&ew_settings_flash); assert(profile()[EP_MOUSE_GAIN]==2000);
    ew_settings_begin(); ew_settings_edit.word[0]=3000; unsigned bad;
    assert(!ew_settings_validate(&ew_settings_edit,&bad) && bad==0);
    ew_settings_begin(); ew_settings_edit.word[EW_CAL_WORDS+EP_NAME]=0;
    assert(!ew_settings_validate(&ew_settings_edit,&bad));
    ew_settings_begin(); ew_settings_edit.word[EW_CAL_WORDS+EP_ACTIONS+1]=0xA5;
    assert(!ew_settings_validate(&ew_settings_edit,&bad));
    ew_settings_cancel(); assert(!ew_settings_editing);
}
static void key_migration(void) {
    /* Simulate the original schema-1 bank with no private key metadata. */
    memcpy(test_flash,saved_flash,sizeof(test_flash));
    test_flash[0]=0x35;
    uint32_t old_header[]={1,EW_LEGACY_WORDS*4}; memcpy(test_flash+4,old_header,8);
    uint32_t old_crc=ew_crc32(test_flash+24,EW_LEGACY_WORDS*4); memcpy(test_flash+16,&old_crc,4);
    memset(test_flash+24+EW_LEGACY_WORDS*4,255,EW_SETTINGS_BYTES-EW_LEGACY_WORDS*4);
    uint32_t crc=ew_crc32(test_flash,20);
    for (unsigned i=0;i<4;++i) test_flash[20+i]=(uint8_t)(crc>>(8*i));
    ew_settings_load(&ew_settings_flash);
    assert(ew_settings_migrated && ew_ble_keys_persisted);
    assert(!memcmp(ew_ble_master_keys,saved_flash+4096+8,32));
    test_flash[0]=0x34; crc=ew_crc32(test_flash,20);
    memcpy(test_flash+20,&crc,4);
    memset(test_flash+4096,255,48);
    ew_settings_load(&ew_settings_flash);
    assert(ew_settings_persisted && ew_ble_keys_ready && !ew_ble_keys_persisted && ew_settings_migrated);
    assert(ew_settings_live.word[EG_SLEEP_SECONDS]==90 && ew_settings_live.word[EG_MOTOR_CAP]==50);
    uint32_t payload_crc=ew_settings_crc(&ew_settings_saved);
    uint8_t keys[32]; memcpy(keys,ew_ble_master_keys,32);
    unsigned erases=test_erases;
    ew_settings_begin(); assert(ew_settings_save(&ew_settings_flash,payload_crc));
    assert(test_erases==erases+1 && ew_settings_generation==2);
    ew_settings_load(&ew_settings_flash);
    assert(ew_ble_keys_persisted && !memcmp(keys,ew_ble_master_keys,32));
    assert(ew_settings_crc(&ew_settings_saved)==payload_crc);
    ew_settings_begin(); assert(ew_settings_save(&ew_settings_flash,payload_crc));
    assert(test_erases==erases+1); /* provision once, then no-op */
    test_flash[EW_SETTINGS_BANK_SIZE+4096+8]^=1;
    ew_settings_load(&ew_settings_flash);
    assert(ew_settings_generation==1 && !ew_ble_keys_persisted);
    assert(ew_settings_crc(&ew_settings_saved)==payload_crc);
    ew_settings_io_t no_rng=ew_settings_flash; no_rng.random=NULL;
    ew_settings_load(&no_rng); ew_settings_begin();
    assert(!ew_ble_keys_ready && !ew_settings_save(&no_rng,payload_crc));
}
static void joystick_keyboard(void) {
    ew_settings_load(NULL);
    for (unsigned slot=0;slot<EW_PROFILE_COUNT;++slot) {
        unsigned offset=34+160*slot, bad=0;
        assert(ew_settings_live.word[offset]==0);
        for (unsigned value=0;value<=4;++value) {
            ew_settings_live.word[offset]=value;
            assert(ew_settings_validate(&ew_settings_live,NULL));
        }
        ew_settings_live.word[offset]=5;
        assert(!ew_settings_validate(&ew_settings_live,&bad) && bad==offset);
        ew_settings_live.word[offset]=0;
    }
    ew_mode_latch(0,false);
    uint32_t *p=profile();
    p[EP_DEVICES]=EW_DEVICE_KEYBOARD|EW_DEVICE_GAMEPAD;
    ew_state_t s={0}; s.adc_valid=true;
    ew_profile_hid_t r;
    uint8_t report[EW_KEYBOARD_SIZE];
    /* Physical up, left, down, right on this PCB, without any modifier. */
    static const uint16_t directions[][3]={
        {4095,2048,0x1A}, {2048,4095,0x04}, {0,2048,0x16}, {2048,0,0x07}
    };
    for (unsigned i=0;i<4;++i) {
        s.adc[0]=directions[i][0]; s.adc[1]=directions[i][1];
        for (unsigned mode=3;mode<=4;++mode) {
            ew_profile_hid_reset(&r); p[EP_JOY_KEYS]=mode;
            ew_profile_hid_update(&r,&s,0);
            ew_profile_hid_update(&r,&s,42);
            assert(ew_profile_hid_report(&r,3,report)==8);
            assert(!report[0] && report[2]==directions[i][2] && !report[3]);
            s.adc_valid=false; ew_profile_hid_update(&r,&s,43);
            assert(ew_profile_hid_report(&r,3,report)==8 && !report[2]);
            s.adc_valid=true;
        }
    }
    /* Each diagonal exercises both signed axes. Reports sort usages numerically. */
    static const uint8_t pairs[][2]={{0x07,0x1A},{0x04,0x16}};
    for (unsigned i=0;i<2;++i) {
        ew_profile_hid_reset(&r);
        p[EP_JOY_KEYS]=3; p[EP_JOY_THRESHOLD]=512;
        s.adc[0]=i ? 1535 : 2559; s.adc[1]=i ? 2559 : 1535;
        ew_profile_hid_update(&r,&s,0);
        assert(ew_profile_hid_report(&r,3,report)==8 && !report[2]); /* exactly 512 */
        s.adc[0]=i ? 1534 : 2560; s.adc[1]=i ? 2560 : 1534;
        for (unsigned t=1;t<=101;t+=100) {
            ew_profile_hid_update(&r,&s,t);
            assert(ew_profile_hid_report(&r,3,report)==8 && !report[0]);
            assert(report[2]==pairs[i][0] && report[3]==pairs[i][1] && !report[4]);
            assert(axis(r.gamepad+4)==4095-s.adc[1] && axis(r.gamepad+6)==4095-s.adc[0]);
        }
        s.adc[0]=s.adc[1]=2048;
        ew_profile_hid_update(&r,&s,102);
        assert(ew_profile_hid_report(&r,3,report)==8 && !report[2]);
    }
    /* Full horizontal, half vertical. Verify both layouts at every tick,
     * including a timestamp wrap during the first tap. */
    static const uint8_t keys[][2]={{0x4F,0x52},{0x50,0x51},{0x07,0x1A},{0x04,0x16}};
    for (unsigned i=0;i<4;++i) {
        ew_profile_hid_reset(&r);
        p[EP_JOY_KEYS]=i<2 ? 2 : 4;
        p[EP_JOY_THRESHOLD]=2047; /* interpolation ignores the threshold */
        s.adc[0]=i%2 ? 1023 : 3071; s.adc[1]=i%2 ? 4095 : 0;
        for (unsigned t=0;t<=1020;++t) {
            ew_profile_hid_update(&r,&s,UINT32_MAX-50+t);
            assert(ew_profile_hid_report(&r,3,report)==8);
            unsigned sample=t*24/1000;
            bool tap=sample && t-(sample*1000+23)/24<20;
            assert(report[2]==(tap ? keys[i][0] : 0));
            assert(report[3]==(tap && sample%2==0 ? keys[i][1] : 0));
            assert(!report[0] && !report[4]);
        }
    }
    p[EP_DEVICES]=EW_DEVICE_GAMEPAD; p[EP_JOY_KEYS]=3;
    ew_profile_hid_update(&r,&s,1000);
    assert(!ew_profile_hid_report(&r,3,report) && !key_down(&r,0x04));
}
static void input(void) {
    ew_settings_load(NULL); ew_mode_latch(0,false); ew_profile_hid_t r; ew_profile_hid_reset(&r);
    ew_state_t s={0}; s.adc_valid=true; s.paw_valid=true; s.strain_ready=true;
    for (unsigned i=0;i<4;++i) s.adc[i]=2048;
    s.strain_raw=4095;
    ew_profile_hid_update(&r,&s,0); assert(axis(r.gamepad+4)==2047);
    s.adc[1]=0; s.adc[0]=4095; ew_profile_hid_update(&r,&s,10);
    assert(axis(r.gamepad+4)==4095 && axis(r.gamepad+6)==0);
    uint32_t *p=profile(); p[EP_DEVICES]=7; p[EP_GYRO_MODE]=0;
    p[EP_ACTIONS+4*5+1]=0x13; /* physical B -> p held */
    s.buttons=1u<<5; ew_profile_hid_update(&r,&s,20); assert(key_down(&r,0x13));
    s.buttons=0; ew_profile_hid_update(&r,&s,30); assert(!key_down(&r,0x13));
    p[EP_ACTIONS+4*5+2]=2; s.buttons=1u<<5; ew_profile_hid_update(&r,&s,40);
    assert(key_down(&r,0x13) && r.keyboard[0]==2);
    ew_profile_hid_update(&r,&s,200); assert(key_down(&r,0x13)); /* stalled transport retains pulse */
    ew_profile_hid_sent(&r,3,r.keyboard); ew_profile_hid_update(&r,&s,301);
    assert(!key_down(&r,0x13) && r.keyboard[0]==0); /* no retrigger while held */
    p[EP_JOY_KEYS]=1; s.buttons=0; ew_profile_hid_update(&r,&s,210);
    assert(key_down(&r,0x4F) && key_down(&r,0x52));
    p[EP_JOY_KEYS]=2; s.adc[0]=2048; s.adc[1]=1024;
    ew_profile_hid_reset(&r); unsigned edges=0; bool previous=false;
    for (unsigned t=0;t<=1000;++t) {
        ew_profile_hid_update(&r,&s,t); bool current=key_down(&r,0x4F);
        if (current && !previous) ++edges;
        previous=current;
    }
    assert(edges>=11 && edges<=12);
    p[EP_JOY_KEYS]=0; p[EP_BALL_MODE]=1; ew_profile_hid_reset(&r); s.x_total=s.y_total=0;
    ew_profile_hid_update(&r,&s,0); s.y_total=100; ew_profile_hid_update(&r,&s,10);
    assert(axis(r.gamepad+8)==4095); ew_profile_hid_update(&r,&s,100); assert(axis(r.gamepad+8)==4095);
    p[EP_BALL_MODE]=2; p[EP_RELAX_MS]=50; ew_profile_hid_update(&r,&s,150); assert(axis(r.gamepad+8)<4095);
    s.paw_valid=false; ew_profile_hid_update(&r,&s,160); assert(axis(r.gamepad+8)==2048);
    p[EP_BALL_MODE]=3; ew_profile_hid_reset(&r); s.paw_valid=true; s.x_total=s.y_total=0;
    ew_profile_hid_update(&r,&s,0); s.x_total=1; ew_profile_hid_update(&r,&s,5);
    assert(axis(r.gamepad+10)==2048); s.x_total=2; ew_profile_hid_update(&r,&s,10);
    assert(axis(r.gamepad+10)==1984); /* Accumulate full 10 ms, not each sensor tick. */
    /* Pressure redirects only optical Y; sensitivity decreases with pressure. */
    p[EP_PRESSURE_FLAGS]=7; p[EP_SCROLL_DIVISOR]=1; p[EP_ACTIONS+4*17+3]=1;
    ew_profile_hid_reset(&r); s.paw_valid=true; s.strain_raw=4095; s.x_total=s.y_total=0;
    ew_profile_hid_update(&r,&s,0); s.strain_raw=0; s.x_total=10; s.y_total=10;
    ew_profile_hid_update(&r,&s,10);
    assert(r.mouse.pending_x==1 && r.mouse.pending_y==0 && r.mouse.pending_wheel==10 && r.mouse_buttons==1);
    s.adc_valid=false; ew_profile_hid_update(&r,&s,20); assert(!r.pressure && !r.mouse_buttons);
    p[EP_GYRO_MODE]=3; p[EP_ACTIONS+4*19+1]=0x2C; s.imu_valid=true; s.gyro[2]=-20000;
    ew_profile_hid_update(&r,&s,30); ew_profile_hid_update(&r,&s,70); assert(key_down(&r,0x2C));
    ew_profile_hid_sent(&r,3,r.keyboard); ew_profile_hid_update(&r,&s,200); assert(!key_down(&r,0x2C));
    ew_profile_hid_update(&r,&s,800); assert(!key_down(&r,0x2C)); /* must return below threshold */
    /* Recovery does not depend on profile contents, and suppresses selectors. */
    ew_mode_latch(EW_BUTTON_FUNCTION|EW_BUTTON_A,false); assert(ew_mode==EW_MODE_DIAGNOSTIC);
    assert(ew_mode_buttons(EW_BUTTON_FUNCTION|EW_BUTTON_A)==0);
    ew_mode_latch(0,true); assert(ew_mode==EW_MODE_DIAGNOSTIC);
    uint32_t uid[]={1,2,3}; uint8_t a[6],b[6]; ew_profile_identity(0,uid,a); ew_profile_identity(1,uid,b);
    assert(memcmp(a,b,6) && (a[5]&0xC0)==0xC0);
    p[EP_MOUSE_GAIN]++; ew_profile_identity(0,uid,b); assert(!memcmp(a,b,6));
    p[EP_NAME]^=1; ew_profile_identity(0,uid,b); assert(memcmp(a,b,6));
    /* Keyboard rollover never drops modifiers; releasing keys clears it. */
    ew_mode_latch(0,false); ew_profile_hid_reset(&r); uint8_t report[EW_HID_MAX_SIZE];
    r.keyboard[0]=3; for (unsigned k=4;k<11;++k) r.keyboard[1+k/8]|=(uint8_t)(1u<<(k%8));
    assert(ew_profile_hid_report(&r,3,report)==8 && report[0]==3);
    for (unsigned i=2;i<8;++i) assert(report[i]==1);
    r.keyboard[2]=0; assert(ew_profile_hid_report(&r,3,report)==8 && report[2]==4);
    /* Gyro always-on performs bias estimation before output, including gain 1. */
    ew_profile_hid_reset(&r); memset(&s,0,sizeof(s)); s.imu_valid=true;
    p[EP_GYRO_MODE]=1; p[EP_GYRO_GAIN]=1;
    for (unsigned t=0;t<=650;t+=10) ew_profile_hid_update(&r,&s,t);
    s.gyro[2]=-1310;
    for (unsigned t=660;t<=1650;t+=10) ew_profile_hid_update(&r,&s,t);
    assert(r.mouse.pending_x==10);
    s.imu_valid=false; ew_profile_hid_update(&r,&s,1660); assert(r.gyro.gyro_samples==0);
}
int main(void) {
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR); _set_abort_behavior(0,_WRITE_ABORT_MSG|_CALL_REPORTFAULT);
#endif
    storage(); key_migration(); descriptors(); joystick_keyboard(); input(); puts("Profiles: torn saves, key migration, validation, descriptors, mappings, pressure, gestures and identity passed"); return 0; }
