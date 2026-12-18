#include "main.h"
#include "ew_app.h"
#include "ew_profile_hid.h"
#include "ew_mode.h"
#include "tusb.h"
#include <string.h>
static ew_profile_hid_t runtime;
static bool connected;
static uint8_t next_id=1;
static uint32_t report_at, status_at;
static void status_report(uint8_t out[8]) {
    out[0]=EW_FW_MAJOR; out[1]=EW_FW_MINOR; out[2]=EW_FW_PATCH; out[3]=(uint8_t)ew_profile_slot;
    out[4]=ew_mode_devices(); out[5]=ew_state.battery_percent;
    out[6]=ew_state.fault_n; out[7]=ew_state.ble_state;
}
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t id, hid_report_type_t type,
                              uint8_t *buffer, uint16_t requested) {
    (void)instance;
    if (type!=HID_REPORT_TYPE_INPUT) return 0;
    uint8_t report[EW_HID_MAX_SIZE];
    unsigned length;
    if (ew_mode_ble()) { if (id!=4) return 0; status_report(report); length=8; }
    else length=ew_profile_hid_report(&runtime,id,report);
    /* GET_REPORT must not replay relative movement or acknowledge a pulse. */
    if (id==2 && length) memset(report+1,0,EW_MOUSE_SIZE-1);
    if (length>requested) length=requested;
    memcpy(buffer,report,length); return (uint16_t)length;
}
void tud_hid_set_report_cb(uint8_t instance, uint8_t id, hid_report_type_t type,
                           uint8_t const *buffer, uint16_t length) {
    (void)instance; (void)id; (void)type; (void)buffer; (void)length;
}
void ew_usb_task(void) {
    if (ew_mode_ble()) {
        uint32_t now=HAL_GetTick();
        if (tud_mounted() && !tud_suspended() && tud_hid_ready() && ew_due(now,status_at)) {
            uint8_t report[8]; status_report(report);
            if (tud_hid_report(4,report,8)) status_at=now+1000;
        }
        return;
    }
    if (!ew_mode_usb_hid()) return;
    if (!tud_mounted() || tud_suspended()) {
        connected=false; ew_profile_hid_reset(&runtime); return;
    }
    if (!connected) { ew_profile_hid_reset(&runtime); connected=true; next_id=1; }
    ew_state_t state=ew_state; state.buttons=ew_mode_buttons(state.buttons & ~state.timer.consumed);
    uint32_t now=HAL_GetTick(); ew_profile_hid_update(&runtime,&state,now);
    if (!ew_due(now,report_at) || !tud_hid_ready()) return;
    uint8_t report[EW_HID_MAX_SIZE]; unsigned length=0;
    for (unsigned i=0;i<3 && !length;++i) {
        length=ew_profile_hid_report(&runtime,next_id,report);
        if (!length) next_id=(uint8_t)(next_id%3+1);
    }
    if (!length || !tud_hid_report(next_id,report,(uint16_t)length)) return;
    ew_profile_hid_sent(&runtime,next_id,report); next_id=(uint8_t)(next_id%3+1);
    report_at=now+5;
}
