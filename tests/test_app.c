#include "ew_app.h"
#include "ew_mode.h"
#include "ew_profiles.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
uint32_t SystemCoreClock = 64000000;
static uint32_t now, chunk=4096, hw_ticks;
static bool active=true, suspended;
static char rx[4096], output[16384];
static size_t rx_len, rx_pos, output_len;
static unsigned runs, stops, calibrations, last_side;
static uint32_t last_duration;
uint32_t HAL_GetTick(void) { return now; }
void tud_task(void) {}
bool tud_cdc_connected(void) { return active; }
bool tud_suspended(void) { return suspended; }
bool tud_mounted(void) { return active; }
void ew_usb_init(void) {}
void ew_hw_init(void) {}
uint16_t ew_hw_boot_buttons(bool *ghost) { *ghost=false; return EW_BUTTON_Y; }
void ew_usb_task(void) {}
void ew_hw_task(uint32_t time) { (void)time; ++hw_ticks; }
bool ew_haptic_run(unsigned side, uint32_t duration) { ++runs; last_side=side; last_duration=duration; return duration>=1 && duration<=2000; }
bool ew_haptic_run_duty(unsigned side, uint32_t duration, unsigned duty) {
    return duty>=1 && duty<=100 && ew_haptic_run(side,duration);
}
void ew_haptic_stop(void) { ++stops; }
bool ew_strain_command(bool tare, uint32_t known) { ++calibrations; return tare || (known>0 && known<=100000); }
uint32_t tud_cdc_write(const void *data, uint32_t size) {
    if (size>chunk) size=chunk;
    assert(output_len+size<sizeof(output)); memcpy(output+output_len,data,size);
    output_len+=size; output[output_len]=0; return size;
}
uint32_t tud_cdc_write_flush(void) { return 0; }
bool tud_cdc_write_clear(void) { return true; }
void tud_cdc_read_flush(void) { rx_pos=rx_len=0; }
uint32_t tud_cdc_available(void) { return (uint32_t)(rx_len-rx_pos); }
uint32_t tud_cdc_read(void *data, uint32_t size) {
    assert(size==1 && rx_pos<rx_len); *(char *)data=rx[rx_pos++]; return 1;
}
static void pump(unsigned n) { while(n--) ew_app_task(); }
static void feed(const char *s) {
    assert(rx_pos==rx_len); rx_pos=0; rx_len=strlen(s); memcpy(rx,s,rx_len); pump(8);
}
static void clear_output(void) { output_len=0; output[0]=0; }
static void expect(const char *s) { assert(strstr(output,s)); }
static void settings_protocol(void) {
    clear_output(); feed("100 SETTINGS STATUS\n101 SETTINGS GET SAVED 0 4\n");
    expect("\"schema\":2"); expect("\"data\":[0,2048,4095,0]");
    clear_output(); feed("102 SETTINGS SET 37 2000\n"); expect("begin_required");
    clear_output(); feed("103 SETTINGS BEGIN\n104 SETTINGS BEGIN\n105 SETTINGS SET 37 2000\n106 SETTINGS VALIDATE\n");
    expect("edit_in_progress"); expect("\"id\":106,\"ok\":true");
    assert(ew_settings_edit.word[37]==2000 && ew_settings_live.word[37]==1000);
    clear_output(); feed("107 SETTINGS SAVE 0\n108 SETTINGS SET 0 4000\n109 SETTINGS VALIDATE\n");
    expect("crc_mismatch"); expect("settings_invalid");
    clear_output(); feed("110 SETTINGS SET 0 0\n111 SETTINGS GET EDIT 991 2\n"); expect("settings_range_or_view");
    clear_output(); feed("120 SETTINGS SET 354 5\n121 SETTINGS VALIDATE\n");
    expect("\"result\":\"settings_invalid\",\"bad_word\":354");
    clear_output(); feed("122 SETTINGS SET 33 7\n123 SETTINGS SET 34 3\n124 SETTINGS SET 353 7\n125 SETTINGS SET 354 4\n");
    feed("126 SETTINGS VALIDATE\n127 SETTINGS GET EDIT 353 3\n");
    expect("\"id\":126,\"ok\":true"); expect("\"offset\":353,\"data\":[7,4,512]");
    char save[80]; snprintf(save,sizeof(save),"112 SETTINGS SAVE %lu\n",(unsigned long)ew_settings_crc(&ew_settings_edit));
    clear_output(); feed(save); expect("\"id\":112,\"ok\":true");
    assert(ew_settings_persisted && ew_settings_saved.word[37]==2000 && ew_settings_live.word[37]==1000);
    assert(ew_settings_live.word[34]==0 && ew_settings_live.word[354]==0);
    clear_output(); feed("128 SETTINGS GET SAVED 33 2\n129 SETTINGS GET SAVED 353 2\n");
    expect("\"data\":[7,3]"); expect("\"data\":[7,4]");
    clear_output(); feed("113 SETTINGS STATUS\n114 SETTINGS BEGIN\n115 SETTINGS DEFAULTS\n"); expect("\"restart_required\":true");
    assert(ew_settings_editing && ew_settings_edit.word[37]==1000);
    active=false; pump(2); assert(!ew_settings_editing);
    active=true; feed("116 SETTINGS BEGIN\n117 SETTINGS ABORT\n"); assert(!ew_settings_editing);
    ew_settings_load(&ew_settings_flash); assert(ew_settings_live.word[37]==2000);
    assert(ew_settings_live.word[34]==3 && ew_settings_live.word[354]==4);
    clear_output();
}
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts);
void tud_suspend_cb(bool remote);
int main(int argc, char **argv) {
    ew_app_init();
    if (argc==2 && !strcmp(argv[1],"--report")) {
        ew_state.buttons=65535; ew_state.accel[0]=INT16_MIN;
        ew_state.gyro[2]=INT16_MAX; ew_state.x_total=UINT32_MAX;
        ew_state.strain_scale=INT32_MIN; ew_state.strain_mn=INT32_MAX;
        ew_state.paw_errors=UINT32_MAX; ew_state.paw_overflows=UINT32_MAX;
        pump(4); fputs(output,stdout); return 0;
    }
    feed("1 REPORT 0\n"); expect("\"id\":1,\"ok\":true"); clear_output();
    feed("2 PI"); assert(output_len==0);
    feed("NG\r\n3 INFO\n"); expect("\"id\":2,\"ok\":true"); expect("\"type\":\"info\"");
    expect("\"firmware\":\"1.6.0\""); expect("\"sysclk_hz\":64000000"); clear_output();
    feed("4 HAPTIC L 250\n5 HAPTIC R 500\n6 STOP\n");
    assert(runs==2 && last_side==1 && last_duration==500 && stops>=1);
    feed("7 HAPTIC R -1\n8 HAPTIC L 4294967296\n9 HAPTIC X 50\n10 HAPTIC L 2001\n");
    assert(runs==3); expect("motor_unavailable_or_range"); expect("command_or_range");
    feed("30 HAPTIC L 1000 100\n31 HAPTIC R 1000 101\n32 HAPTIC L 1000 -1\n33 HAPTIC L 1000 0\n");
    assert(runs==4 && last_side==0 && last_duration==1000);
    expect("\"id\":30,\"ok\":true"); expect("\"id\":31,\"ok\":false");
    feed("11 STRAIN TARE\n12 STRAIN CAL 1000\n13 STRAIN CAL 0\n");
    assert(calibrations==3); expect("calibration_unavailable"); clear_output();
    feed("14 PING extra\n4294967296 PING\n"); expect("syntax"); expect("command_or_range");
    char long_line[180]; memset(long_line,'x',sizeof(long_line)); long_line[178]='\n'; long_line[179]=0;
    feed(long_line); expect("line_invalid"); clear_output();
    feed("15 PING\n"); expect("\"id\":15,\"ok\":true"); clear_output();
    chunk=1; feed("16 PING\n17 PING\n"); pump(300);
    expect("\"id\":16,\"ok\":true"); expect("\"id\":17,\"ok\":true"); clear_output();
    chunk=0; feed("18 PING\n"); unsigned before=hw_ticks; pump(100);
    assert(hw_ticks==before+100);
    active=false; tud_cdc_line_state_cb(0,false,false); pump(2);
    active=true; chunk=4096; feed("19 REPORT 0\n20 PING\n");
    assert(!strstr(output,"\"id\":18")); expect("\"id\":20,\"ok\":true");
    unsigned old_stops=stops; suspended=true; tud_suspend_cb(false); pump(1);
    assert(stops>old_stops);
    suspended=false; settings_protocol();
    puts("Application transport tests passed"); return 0;
}
