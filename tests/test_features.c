#include "ew_features.h"
#include "ew_mode.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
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
    uint32_t colors[8]; for(unsigned i=0;i<8;++i) colors[i]=0x123456;
    ew_battery_colors(colors,0,3400,true,false,false,false); assert(colors[0]==0x804000 && !colors[7]);
    ew_battery_colors(colors,250,3200,true,false,false,false); assert(!colors[0]);
    ew_battery_colors(colors,500,3200,true,false,false,false); assert(colors[0]==0x800000);
    for(unsigned i=0;i<8;++i) colors[i]=0x123456;
    ew_battery_colors(colors,500,3200,true,true,true,true); assert(colors[0]==0x123456);
    ew_battery_colors(colors,500,4200,true,true,true,false);
    assert(!colors[0] && colors[4]==0x008000 && colors[7]==0x008000);
    ew_battery_colors(colors,500,3000,true,true,true,false); assert(colors[4]==0x800000 && colors[7]==0x800000);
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
    ew_activity_t activity={0}; ew_state_t state={0};
    state.adc_valid=true; state.imu_valid=true; state.paw_valid=true; state.scroll_valid=true;
    for(unsigned i=0;i<4;++i) state.adc[i]=2048;
    state.accel[2]=16384; state.strain_raw=4085; state.scroll_angle=16380;
    ew_activity_update(&activity,&state,UINT32_MAX-100); uint32_t first=activity.last;
    state.adc[0]+=10; state.gyro[0]=50; state.scroll_angle=4;
    ew_activity_update(&activity,&state,UINT32_MAX-50); assert(activity.last==first); /* noise and wheel wrap */
    state.adc[0]+=30; ew_activity_update(&activity,&state,0); assert(activity.last==0);
    state.buttons=1; ew_activity_update(&activity,&state,40); assert(activity.last==40);
    state.buttons=0; state.gyro[2]=700; ew_activity_update(&activity,&state,80); assert(activity.last==80);
    state.gyro[2]=0; state.x_total=1; ew_activity_update(&activity,&state,120); assert(activity.last==120);
    uint8_t frame[1024]; ew_oled_render(frame,32,100);
    assert(frame[128+10] && frame[128+50]);
    for(unsigned i=512;i<1024;++i) assert(!frame[i]);
    uint8_t empty[1024]; ew_oled_render(empty,32,0); assert(memcmp(frame,empty,sizeof(frame)));
    puts("Sleep activity, battery LEDs, motor cap, OLED frame, IR timings and settings validation passed"); return 0;
}
