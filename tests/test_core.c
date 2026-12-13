#include "ew_core.h"
#include "ew_sensors.h"
#include "ew_paw.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static bool bus_ok = true, only_69, data_ready=true;
static uint8_t identity=0x67;
static unsigned writes;
static bool fake_read(uint8_t addr, uint8_t reg, uint8_t *data, uint16_t size) {
    assert(addr == 0x68 || addr == 0x69);
    if (!bus_ok || (only_69 && addr==0x68)) return false;
    memset(data, 0, size);
    if (reg == 0x75) data[0] = identity;
    if (reg == 0x39) data[0] = data_ready;
    if (reg == 0x09) { data[2]=0xFF; data[3]=0xFE; data[8]=0x7F; data[9]=0xFF; }
    return true;
}
static bool fake_write(uint8_t addr, uint8_t reg, uint8_t value) {
    assert(addr == 0x68 || addr == 0x69);
    static const uint8_t expected[][2]={{2,16},{0x20,0x69},{0x21,0x69},{6,0x3F},{0x2B,8},{0x2D,8},{0x1F,15}};
    assert(writes < 7); assert(reg == expected[writes][0]); assert(value == expected[writes][1]);
    ++writes; return bus_ok;
}
static bool scroll_read(uint8_t addr, uint8_t reg, uint8_t *data, uint16_t size) {
    assert(addr == 6 && reg == 3 && size == 2);
    data[0]=0xAB; data[1]=0xCD; return bus_ok;
}
static bool driving, clock_high;
static unsigned falling, rising, bit_index, syncs, reg_index;
static uint8_t address_bits;
static void test_clock(bool high) {
    if (!high) { ++falling; if (falling>8) assert(!driving); }
    else if (!clock_high) ++rising;
    clock_high = high;
}
static void test_output(bool enable) { driving=enable; if (!enable) assert(falling==8); }
static void test_data(bool high) { if (falling && falling<=8) address_bits=(uint8_t)((address_bits<<1)|high); }
static bool test_sample(void) { assert(!driving && !clock_high); return (0xA5 & (0x80 >> bit_index++)) != 0; }
static void test_delay(uint32_t us) { assert(us>=2); }
static void test_resync(void) { ++syncs; }
static uint8_t test_paw_register(uint8_t reg) {
    static const uint8_t order[]={0,1,2,3,4,7};
    assert(reg == order[reg_index++]);
    const uint8_t values[]={0x30,0xD1,0x98,0xFE,0x7F,0,0,42};
    return values[reg];
}
static uint8_t missing_paw(uint8_t reg) { (void)reg; return 0xFF; }
int main(void) {
    ew_line_t line = {0}; uint32_t n;
    const char *s = "42 PING\r\n";
    while (*s) { int r = ew_line_feed(&line, *s++); if (r) assert(!strcmp(line.data, "42 PING")); }
    for (int i=0;i<200;++i) assert(!ew_line_feed(&line, 'x'));
    assert(ew_line_feed(&line, '\n') == -1);
    assert(!ew_line_feed(&line, '\0'));
    assert(ew_line_feed(&line, '\n') == -1);
    assert(!ew_line_feed(&line, '1')); assert(ew_line_feed(&line, '\n') == 1);
    assert(!strcmp(line.data, "1"));
    assert(ew_line_feed(&line, '\r') == 0);
    assert(ew_line_feed(&line, 'x') == 0);
    assert(ew_line_feed(&line, '\n') == -1);
    assert(ew_u32("4294967295", &n) && n == UINT32_MAX);
    assert(!ew_u32("4294967296", &n)); assert(!ew_u32("-1", &n));
    assert(!ew_u32("1x", &n)); assert(!ew_u32("", &n));
    assert(ew_due(3, UINT32_MAX-2)); assert(!ew_due(UINT32_MAX-2, 3));
    ew_buttons_t b = {0};
    assert(ew_buttons_update(&b, 0x8001, 1) == 0);
    assert(ew_buttons_update(&b, 0x8001, 20) == 0);
    assert(ew_buttons_update(&b, 0x8001, 21) == 0x8001);
    assert(ew_buttons_update(&b, 0, 22) == 0x8001);
    assert(ew_buttons_update(&b, 0x8001, 23) == 0x8001);
    assert(ew_buttons_update(&b, 0, 24) == 0x8001);
    assert(ew_buttons_update(&b, 0, 44) == 0);
    assert(ew_matrix_ghost(0x0033)); assert(!ew_matrix_ghost(0x8421));
    assert(ew_battery_mv(0, 3300) == 0);
    assert(ew_battery_mv(4095, 3300) == 4851);
    assert(ew_battery_mv(3545, 3300) == 4199);
    ew_imu_t imu = {0}; ew_state_t state = {0};
    for (uint32_t t=0;t<=70;++t) ew_imu_task(&imu, &state, t, fake_read, fake_write);
    assert(writes == 7 && state.imu_valid);
    assert(state.accel[0] == -2 && state.gyro[0] == 32767);
    bus_ok = false; ew_imu_task(&imu, &state, 80, fake_read, fake_write);
    assert(!state.imu_valid && state.imu_errors == 1 && imu.next == 1080);
    uint32_t pixels[EW_LED_WORDS];
    ew_led_colors(pixels); assert(pixels[0] == 0);
    uint32_t first=0;
    for (unsigned i=1;i<=24;++i) { assert(pixels[i]==20 || pixels[i]==40); first=(first<<1)|(pixels[i]==40); }
    assert(first == 0x000C0C); /* purple 12/255, GRB wire order */
    for (unsigned i=193;i<EW_LED_WORDS;++i) assert(pixels[i] == 0);
    ew_motors_t motors = {0};
    assert(!ew_motor_run(&motors, 0, 2001, 0, true, false));
    assert(!ew_motor_run(&motors, 0, 100, 0, false, false));
    assert(!ew_motor_run(&motors, 0, 100, 0, true, true));
    assert(ew_motor_run(&motors, 0, 100, UINT32_MAX-49, true, false));
    ew_motor_tick(&motors, 49, true, false); assert(motors.duty[0] == 10);
    ew_motor_tick(&motors, 50, true, false); assert(motors.duty[0] == 0);
    assert(ew_motor_run(&motors, 1, 100, 0, true, false));
    ew_motor_tick(&motors, 1, false, false); assert(motors.duty[1] == 0);
    assert(ew_motor_run(&motors, 1, 100, 0, true, false));
    ew_motor_tick(&motors, 1, true, true); assert(motors.duty[1] == 0);
    assert(ew_motor_ccr(10)==320 && ew_motor_ccr(100)==3200 && ew_motor_ccr(0)==0);
    assert(ew_motor_ccr(255)==3200);
    assert(!ew_motor_run_duty(&motors,0,1000,101,0,true,false));
    assert(!ew_motor_run_duty(&motors,0,1000,0,0,true,false));
    assert(ew_motor_run_duty(&motors,0,1000,100,0,true,false));
    ew_motor_tick(&motors,999,true,false); assert(motors.duty[0]==100);
    ew_motor_tick(&motors,1000,true,false); assert(motors.duty[0]==0);
    ew_motor_startup_arm(&motors);
    assert(!ew_motor_startup_tick(&motors,0,false,false) && motors.duty[0]==0);
    uint32_t boot=UINT32_MAX-499;
    assert(ew_motor_startup_tick(&motors,boot,true,false));
    assert(motors.duty[0]==100 && motors.duty[1]==0);
    assert(ew_motor_startup_tick(&motors,boot+249,true,false));
    assert(motors.duty[0]==100 && motors.duty[1]==0);
    assert(ew_motor_startup_tick(&motors,boot+250,true,false));
    assert(!motors.duty[0] && !motors.duty[1]);
    assert(ew_motor_startup_tick(&motors,boot+500,true,false));
    assert(motors.duty[0]==0 && motors.duty[1]==100);
    assert(!ew_motor_startup_tick(&motors,boot+750,true,false));
    assert(!motors.duty[0] && !motors.duty[1]);
    assert(!ew_motor_startup_tick(&motors,1600,true,false)); /* One-shot. */
    ew_motor_startup_arm(&motors); ew_motor_startup_tick(&motors,0,true,false);
    assert(!ew_motor_startup_tick(&motors,10,true,true));
    assert(!ew_motor_startup_tick(&motors,1001,true,false)); /* Fault cancels remaining pulse. */
    ew_motor_startup_arm(&motors); ew_motor_stop(&motors);
    assert(!ew_motor_startup_tick(&motors,0,true,false)); /* Disconnect/STOP before init. */
    ew_motor_startup_arm(&motors); ew_motor_startup_tick(&motors,0,true,false);
    assert(!ew_motor_startup_tick(&motors,3000,true,false)); /* Late tick cannot start right. */
    ew_motor_startup_arm(&motors); ew_motor_startup_tick(&motors,0,true,false);
    assert(ew_motor_run_duty(&motors,1,100,50,5,true,false));
    assert(!motors.duty[0] && motors.duty[1]==50 && motors.startup==3);
    const uint32_t colors[]={0x000C0C,0x000C0C,0x000C0C,0x000C0C,0x0C0C00,0x00000C,0x000C00,0x0C0000};
    for (unsigned led=0;led<8;++led) {
        uint32_t color=0;
        for (unsigned bit=0;bit<24;++bit) color=(color<<1)|(pixels[1+led*24+bit]==40);
        assert(color==colors[led]);
    }
    uint32_t scroll_next = 0; bus_ok = true;
    ew_scroll_task(&scroll_next, &state, 1, scroll_read);
    assert(state.scroll_valid && state.scroll_angle == 0x2AF3);
    bus_ok = false; ew_scroll_task(&scroll_next, &state, 11, scroll_read);
    assert(!state.scroll_valid && state.scroll_errors == 1 && scroll_next == 1011);
    ew_strain_t strain = {0};
    assert(!ew_strain_tare(&strain));
    for (unsigned i=0;i<32;++i) ew_strain_push(&strain, 2000);
    assert(ew_strain_tare(&strain) && strain.zero == 2000);
    assert(!ew_strain_calibrate(&strain, 1000));
    for (unsigned i=0;i<32;++i) ew_strain_push(&strain, 1900);
    assert(ew_strain_calibrate(&strain, 1000) && strain.scale == -10000);
    assert(ew_strain_force(&strain) == 1000);
    assert(!ew_strain_calibrate(&strain, 100001));
    for (unsigned i=0;i<32;++i) ew_strain_push(&strain, 4095);
    assert(!ew_strain_calibrate(&strain, 1000)); assert(!ew_strain_tare(&strain));
    ew_paw_bus_t bus={test_clock,test_output,test_data,test_sample,test_delay};
    clock_high=true;
    assert(ew_paw_read(&bus, 0x83) == 0xA5);
    assert(address_bits==3 && falling==16 && rising==16 && !driving);
    ew_paw_t paw={0};
    ew_paw_task(&paw, &state, 0, test_paw_register, test_resync);
    assert(syncs==1 && paw.next==500 && !state.paw_valid);
    ew_paw_task(&paw, &state, 500, test_paw_register, test_resync);
    assert(state.paw_valid && state.dx == -2 && state.dy == 127 && state.paw_quality == 42);
    assert(state.x_total==UINT32_MAX-1 && state.y_total==127 && state.paw_overflows==1);
    assert(reg_index==6);
    /* Legal alternate IMU address, stale samples and wrong device identity. */
    memset(&imu, 0, sizeof(imu)); memset(&state, 0, sizeof(state));
    bus_ok=true; only_69=true; writes=0;
    for (uint32_t t=0;t<=70;++t) ew_imu_task(&imu, &state, t, fake_read, fake_write);
    assert(state.imu_valid && state.imu_address==0x69 && writes==7);
    data_ready=false; ew_imu_task(&imu, &state, 200, fake_read, fake_write);
    assert(!state.imu_valid && state.imu_errors==1);
    identity=0; ew_imu_task(&imu, &state, 1200, fake_read, fake_write);
    assert(!state.imu_valid && state.imu_errors==2 && writes==7);
    paw.next=0; paw.phase=1;
    ew_paw_task(&paw, &state, 1, missing_paw, test_resync);
    assert(!state.paw_valid && state.paw_errors==1 && paw.phase==0);
    puts("Core tests passed"); return 0;
}
