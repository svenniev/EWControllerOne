#include "main.h"
#include "ew_app.h"
#include "ew_hid.h"
#include "ew_mode.h"
#include "tusb.h"
#include <string.h>
static ew_hid_motion_t usb_motion;
static bool usb_connected, mouse_turn;
static uint32_t usb_report_at;
static ew_state_t input_snapshot(void) {
    ew_state_t state=ew_state; state.buttons=ew_mode_buttons(state.buttons); return state;
}
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t type,
                              uint8_t *buffer, uint16_t requested) {
    (void)instance;
    if (type!=HID_REPORT_TYPE_INPUT) return 0;
    ew_state_t state=input_snapshot();
    uint8_t report[EW_GAMEPAD_SIZE]; uint16_t length;
    if (report_id==1) {
        if (ew_mode_mouse()) ew_hid_gamepad(&state,report);
        else {
            ew_hid_motion_t snapshot=usb_motion;
            ew_hid_gamepad_stick(&snapshot,&state,HAL_GetTick(),report);
        }
        length=EW_GAMEPAD_SIZE;
    }
    else if (report_id==2 && ew_mode_mouse()) {
        ew_hid_motion_t neutral={0}; ew_hid_mouse(&neutral,&state,report); length=EW_MOUSE_SIZE;
    } else return 0;
    if (length>requested) length=requested;
    memcpy(buffer,report,length); return length;
}
void tud_hid_set_report_cb(uint8_t instance, uint8_t id, hid_report_type_t type,
                           uint8_t const *buffer, uint16_t length) {
    (void)instance; (void)id; (void)type; (void)buffer; (void)length;
    /* No output reports are advertised; motor commands remain CDC-only. */
}
void ew_usb_task(void) {
    if (!ew_mode_usb_hid()) return;
    if (!tud_mounted() || tud_suspended()) {
        usb_connected=false; ew_hid_motion_reset(&usb_motion); return;
    }
    ew_state_t state=input_snapshot();
    if (!usb_connected) { ew_hid_motion_reset(&usb_motion); usb_connected=true; }
    ew_hid_motion_update(&usb_motion,&state);
    uint32_t now=HAL_GetTick();
    if (!ew_due(now,usb_report_at) || !tud_hid_ready()) return;
    uint8_t report[EW_GAMEPAD_SIZE];
    if (mouse_turn && ew_mode_mouse()) {
        ew_hid_mouse(&usb_motion,&state,report);
        if (!tud_hid_report(2,report,EW_MOUSE_SIZE)) return;
        ew_hid_mouse_sent(&usb_motion,report);
    } else {
        if (ew_mode_mouse()) ew_hid_gamepad(&state,report);
        else ew_hid_gamepad_stick(&usb_motion,&state,now,report);
        if (!tud_hid_report(1,report,EW_GAMEPAD_SIZE)) return;
    }
    mouse_turn=!mouse_turn;
    usb_report_at=now+(ew_mode_mouse() ? 5 : 10);
}
