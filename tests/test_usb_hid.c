#include "main.h"
#include "ew_app.h"
#include "ew_mode.h"
#include "ew_profiles.h"
#include "ew_hid.h"
#include "tusb.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
ew_state_t ew_state;
static uint32_t now;
static bool mounted=true, suspended, ready=true, accept=true;
static unsigned sent;
static uint8_t last_id, last[32];
static uint16_t last_size;
uint32_t HAL_GetTick(void) { return now; }
bool tud_mounted(void) { return mounted; }
bool tud_suspended(void) { return suspended; }
bool tud_hid_ready(void) { return ready; }
bool tud_hid_report(uint8_t id, const void *report, uint16_t length) {
    assert(length<=sizeof(last));
    if (!accept) return false;
    ++sent; last_id=id; last_size=length; memcpy(last,report,length); return true;
}
uint16_t tud_hid_get_report_cb(uint8_t,uint8_t,hid_report_type_t,uint8_t*,uint16_t);
int main(void) {
    ew_settings_load(NULL);
    ew_mode_latch(EW_BUTTON_B,false);
    ew_state.paw_valid=true; ew_state.scroll_valid=true;
    ew_usb_task(); assert(sent==1 && last_id==1 && last_size==EW_GAMEPAD_SIZE);
    ew_state.buttons=EW_BUTTON_FUNCTION|EW_BUTTON_UP;
    ew_timer_update(&ew_state.timer,ew_state.buttons,false,1);
    now=2; ew_usb_task();
    uint8_t chord[EW_GAMEPAD_SIZE];
    assert(tud_hid_get_report_cb(0,1,HID_REPORT_TYPE_INPUT,chord,sizeof(chord))==sizeof(chord));
    assert(!memcmp(chord,last,4)); /* Neither D-pad nor Function leaks into HID. */
    ew_state.buttons=0; ew_timer_update(&ew_state.timer,0,false,3);
    now=5; ew_state.x_total=13; accept=false; ew_usb_task(); assert(sent==1);
    accept=true; ew_usb_task(); assert(sent==2 && last_id==2 && last[3]==243 && last[4]==255);
    now=10; ew_usb_task(); assert(sent==3 && last_id==1);
    ready=false; now=15; ew_state.x_total=20; ew_usb_task(); assert(sent==3);
    ready=true; ew_usb_task(); assert(last_id==2 && last[3]==249 && last[4]==255);
    /* Drop unreported movement across disconnect and suspend. */
    mounted=false; ew_usb_task(); ew_state.x_total=1000; mounted=true;
    now=20; ew_usb_task(); now=25; ew_usb_task(); assert(last[3]==0);
    suspended=true; now=30; ew_usb_task(); assert(sent==6);
    suspended=false; ew_state.x_total=2000; ew_usb_task();
    now=35; ew_usb_task(); assert(last[3]==0);
    uint8_t buffer[32]; memset(buffer,0xA5,sizeof(buffer));
    assert(tud_hid_get_report_cb(0,1,HID_REPORT_TYPE_INPUT,buffer,2)==2 && buffer[2]==0xA5);
    assert(tud_hid_get_report_cb(0,3,HID_REPORT_TYPE_INPUT,buffer,32)==0);
    assert(tud_hid_get_report_cb(0,1,HID_REPORT_TYPE_OUTPUT,buffer,32)==0);
    ew_mode_latch(EW_BUTTON_X,false); now=40; ew_state.x_total+=2; ew_usb_task();
    assert(last_id==1 && last_size==EW_GAMEPAD_SIZE && (last[10]|last[11]<<8)==1984);
    assert(tud_hid_get_report_cb(0,1,HID_REPORT_TYPE_INPUT,buffer,32)==EW_GAMEPAD_SIZE);
    assert((buffer[10]|buffer[11]<<8)==1984);
    assert(tud_hid_get_report_cb(0,2,HID_REPORT_TYPE_INPUT,buffer,32)==0);
    unsigned before=sent; ew_mode_latch(0,false); now=50; ew_usb_task(); assert(sent==before+1 && last_id==4 && last_size==8);
    assert(last[0]==1 && last[1]==6 && last[2]==0 && last[4]==3); before=sent;
    ew_mode_latch(EW_BUTTON_Y,false); ew_usb_task(); assert(sent==before);
    /* A keyboard-only profile enumerates/schedules report 3 without gamepad
     * or mouse reports. A stalled release must be retried after readiness. */
    uint32_t *p=ew_settings_live.word+EW_CAL_WORDS+2*EW_PROFILE_WORDS;
    p[EP_DEVICES]=4; p[EP_ACTIONS+4+1]=0x13; p[EP_ACTIONS+4+2]=2;
    ew_mode_latch(EW_BUTTON_B,false); mounted=false; ew_usb_task(); mounted=true;
    now=100; ew_state.buttons=0; ew_usb_task(); assert(last_id==3 && last_size==8 && last[0]==0);
    now=105; ew_state.buttons=EW_BUTTON_A; ew_usb_task(); assert(last_id==3 && last[0]==2 && last[2]==0x13);
    now=300; accept=false; before=sent; ew_usb_task(); assert(sent==before);
    accept=true; ew_usb_task(); assert(last[0]==0 && last[2]==0);
    p[EP_JOY_KEYS]=EW_JOY_THRESHOLD_WASD;
    ew_state.adc_valid=true; ew_state.buttons=0;
    ew_state.adc[0]=4095; ew_state.adc[1]=0;
    now=305; ew_usb_task();
    assert(last_id==3 && !last[0] && last[2]==0x07 && last[3]==0x1A && !last[4]);
    ew_state.adc[0]=ew_state.adc[1]=2048;
    now=310; ew_usb_task(); assert(last_id==3 && !last[2]);
    puts("USB HID scheduling, retry, reconnect, selectors and report requests passed");
    return 0;
}
