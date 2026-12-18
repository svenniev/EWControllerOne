#include "ew_app.h"
#include "ew_board_config.h"
#include "ew_mode.h"
#include "ew_profiles.h"
#include "ew_settings_protocol.h"
#include "main.h"
#include "tusb.h"
#include <stdio.h>
#include <string.h>
ew_state_t ew_state;
static ew_line_t input;
static uint32_t report_at, sequence, dropped;
static uint32_t report_ms = 50;
/* One pending frame. Never interleave a reply with a partially transmitted report. */
static char tx[2048];
static size_t tx_len, tx_sent;
static bool connected;

static void reply(uint32_t id, const char *error) {
    int n = snprintf(tx, sizeof(tx), "{\"type\":\"reply\",\"v\":1,\"id\":%lu,\"ok\":%s,\"result\":\"%s\"}\n",
        (unsigned long)id, error ? "false" : "true", error ? error : "ok");
    tx_len = (size_t)n; tx_sent = 0;
}
static void command(char *line) {
    char *words[6]; unsigned count = 0;
    char *p = strtok(line, " ");
    while (p && count < 6) { words[count++] = p; p = strtok(NULL, " "); }
    uint32_t id, value;
    if (p || count < 2 || !ew_u32(words[0], &id)) { reply(0, "syntax"); return; }
    size_t settings=ew_settings_command(id,count,words,tx,sizeof(tx));
    if (settings) { tx_len=settings; tx_sent=0; return; }
    if (!strcmp(words[1], "PING") && count == 2) { reply(id, NULL); }
    else if (!strcmp(words[1], "INFO") && count == 2) {
        tx_len = (size_t)snprintf(tx, sizeof(tx), "{\"type\":\"info\",\"v\":1,\"id\":%lu,\"ok\":true,\"firmware\":\"%u.%u.%u\",\"board\":\"EWControllerOne\",\"report_ms\":%lu,\"sysclk_hz\":%lu,\"calibration_persistent\":true,\"settings_schema\":2,\"profile_slots\":5}\n",
            (unsigned long)id, EW_FW_MAJOR, EW_FW_MINOR, EW_FW_PATCH, (unsigned long)report_ms, (unsigned long)SystemCoreClock); tx_sent = 0;
    } else if (!strcmp(words[1], "REPORT") && count == 3 && ew_u32(words[2], &value)
               && (value == 0 || (value >= 20 && value <= 1000))) {
        report_ms = value; report_at = HAL_GetTick() + value; reply(id, NULL);
    } else if (!strcmp(words[1], "HAPTIC") && (count == 4 || count == 5) && ew_u32(words[3], &value)
               && (!strcmp(words[2], "L") || !strcmp(words[2], "R"))) {
        uint32_t duty=10;
        bool ok=count==4 ? ew_haptic_run(words[2][0]=='R',value) :
            ew_u32(words[4],&duty) && ew_haptic_run_duty(words[2][0]=='R',value,duty);
        reply(id, ok ? NULL : "motor_unavailable_or_range");
    } else if (!strcmp(words[1], "STOP") && count == 2) {
        ew_haptic_stop(); reply(id, NULL);
    } else if (!strcmp(words[1], "STRAIN") && count == 3 && !strcmp(words[2], "TARE")) {
        reply(id, ew_strain_command(true, 0) ? NULL : "calibration_unavailable");
    } else if (!strcmp(words[1], "STRAIN") && count == 4 && !strcmp(words[2], "CAL") && ew_u32(words[3], &value)) {
        reply(id, ew_strain_command(false, value) ? NULL : "calibration_unavailable");
    } else { reply(id, "command_or_range"); }
}
static void report(uint32_t now) {
    int n = snprintf(tx, sizeof(tx), "{\"type\":\"report\","
        "\"v\":1,"
        "\"seq\":%lu,"
        "\"ms\":%lu,"
        "\"dropped\":%lu,"
        "\"buttons\":%u,"
        "\"matrix_ghost\":%u,"
        "\"adc_valid\":%u,"
        "\"battery_raw\":%u,"
        "\"battery_mv\":%u,"
        "\"vdda_mv\":%u,"
        "\"bq\":[%u,%u,%u,%u,%u],"
        "\"last_bq\":[%u,%u,%u,%u,%u],\"last_supply_ms\":%lu,"
        "\"imu_valid\":%u,"
        "\"imu_id\":%u,"
        "\"imu_address\":%u,"
        "\"imu_errors\":%lu,"
        "\"imu_int\":[%u,%u],"
        "\"accel\":[%d,%d,%d],"
        "\"gyro\":[%d,%d,%d],"
        "\"temp_raw\":%d,"
        "\"led_ok\":%u,"
        "\"analog\":[%u,%u,%u,%u],"
        "\"haptic\":[%u,%u],"
        "\"haptic_ccr\":[%u,%u],\"haptic_pins\":[%u,%u],"
        "\"fault_n\":%u,"
        "\"scroll_valid\":%u,"
        "\"scroll_angle\":%u,"
        "\"scroll_push_n\":%u,"
        "\"scroll_pressed\":%u,"
        "\"scroll_errors\":%lu,"
        "\"strain_raw\":%u,"
        "\"strain_ready\":%u,"
        "\"strain_tared\":%u,"
        "\"strain_calibrated\":%u,"
        "\"strain_zero\":%ld,"
        "\"strain_scale_un\":%ld,"
        "\"strain_mn\":%ld,"
        "\"paw_enabled\":%u,"
        "\"paw_valid\":%u,"
        "\"paw_id\":[%u,%u],"
        "\"paw_motion_n\":%u,"
        "\"paw_status\":%u,"
        "\"paw_quality\":%u,"
        "\"paw_delta\":[%d,%d],"
        "\"paw_total\":[%lu,%lu],"
        "\"paw_errors\":%lu,"
        "\"paw_overflows\":%lu,"
        "\"ble_state\":%u,\"ble_error\":%u,\"ble_stage\":%u,"
        "\"ble_encrypted\":%u,\"ble_subscribed\":%u,\"ble_reports\":%lu,"
        "\"mode\":\"%s\",\"battery_percent\":%u,\"power_state\":%u,\"idle_ms\":%lu,\"sleep_count\":%lu,\"wake_count\":%lu,\"wake_reason\":%u,\"motion_wake_ready\":%u,\"oled_active\":%u,\"oled_errors\":%lu,\"ir_ready\":%u,\"ir_busy\":%u,\"ir_frames\":%lu,\"ir_errors\":%lu,"
        "\"charging\":%u,\"battery_valid\":%u,\"motor_enabled\":%u,\"timer_ms\":%lu,\"timer_editing\":%u,\"reset_flags\":%lu}\n",
        (unsigned long)sequence++, (unsigned long)now, (unsigned long)dropped, ew_state.buttons, ew_state.matrix_ghost, ew_state.adc_valid, ew_state.battery_raw, ew_state.battery_mv, ew_state.vdda_mv,
        ew_state.en1, ew_state.en2, ew_state.nce, ew_state.pgood_n, ew_state.chg_n,
        ew_state.last_bq[0],ew_state.last_bq[1],ew_state.last_bq[2],ew_state.last_bq[3],
        ew_state.last_bq[4],(unsigned long)ew_state.last_supply_ms,
        ew_state.imu_valid, ew_state.imu_id, ew_state.imu_address, (unsigned long)ew_state.imu_errors, ew_state.int1, ew_state.int2,
        ew_state.accel[0], ew_state.accel[1], ew_state.accel[2], ew_state.gyro[0], ew_state.gyro[1], ew_state.gyro[2], ew_state.temperature, ew_state.led_ok, ew_state.adc[0], ew_state.adc[1], ew_state.adc[2], ew_state.adc[3], ew_state.motor_left, ew_state.motor_right,
        ew_state.motor_ccr_left, ew_state.motor_ccr_right, ew_state.motor_pin_left, ew_state.motor_pin_right,
        ew_state.fault_n, ew_state.scroll_valid, ew_state.scroll_angle, ew_state.scroll_push_n, ew_state.scroll_pressed, (unsigned long)ew_state.scroll_errors,
        ew_state.strain_raw, ew_state.strain_ready, ew_state.strain_tared, ew_state.strain_calibrated,
        (long)ew_state.strain_zero, (long)ew_state.strain_scale, (long)ew_state.strain_mn,
        EW_ENABLE_PAW3205, ew_state.paw_valid, ew_state.paw_id1, ew_state.paw_id2, ew_state.paw_motion_n, ew_state.paw_status,
        ew_state.paw_quality, ew_state.dx, ew_state.dy, (unsigned long)ew_state.x_total, (unsigned long)ew_state.y_total,
        (unsigned long)ew_state.paw_errors, (unsigned long)ew_state.paw_overflows,
        ew_state.ble_state, ew_state.ble_error, ew_state.ble_stage,
        ew_state.ble_encrypted, ew_state.ble_subscribed, (unsigned long)ew_state.ble_reports,
        ew_mode_name(), ew_state.battery_percent,
        ew_state.power_state,(unsigned long)ew_state.idle_ms,(unsigned long)ew_state.sleep_count,
        (unsigned long)ew_state.wake_count,ew_state.wake_reason,ew_state.motion_wake_ready,
        ew_state.oled_active,(unsigned long)ew_state.oled_errors,ew_state.ir_ready,ew_state.ir_busy,
        (unsigned long)ew_state.ir_frames,(unsigned long)ew_state.ir_errors,
        ew_state.charging,ew_state.battery_valid,ew_state.motor_enabled,
        (unsigned long)ew_state.timer.remaining_ms,ew_state.timer.editing,(unsigned long)ew_state.reset_flags);
    tx_len = n > 0 && (size_t)n < sizeof(tx) ? (size_t)n : 0; tx_sent = 0;
}
static void session_end(void) {
    ew_haptic_stop(); ew_settings_cancel(); connected = false; tx_len = tx_sent = 0;
    memset(&input, 0, sizeof(input));
    if (ew_mode==EW_MODE_DIAGNOSTIC) { tud_cdc_write_clear(); tud_cdc_read_flush(); }
}
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) {
    /* Initial enumeration can send DTR=0 without ending any session. */
    (void)itf; (void)rts; if (!dtr && connected) session_end();
}
void tud_umount_cb(void) { session_end(); }
void tud_suspend_cb(bool remote_wakeup_en) { (void)remote_wakeup_en; session_end(); }
void ew_app_init(void) {
    ew_settings_load(&ew_settings_flash);
    ew_hw_init();
    bool ghost=false;
    uint16_t buttons=ew_hw_boot_buttons(&ghost);
    ew_mode_latch(buttons,ghost);
    ew_usb_init();
    ew_hw_task(HAL_GetTick()); /* Populate ADC before the Battery Service is read. */
}
void ew_app_task(void) {
    tud_task();
    uint32_t now = HAL_GetTick();
    ew_hw_task(now);
    ew_usb_task();
    if (ew_mode!=EW_MODE_DIAGNOSTIC) return;
    bool active = tud_cdc_connected() && !tud_suspended();
    if (!active) {
        if (connected) session_end();
        return;
    }
    if (!connected) { connected = true; report_at = now; }
    if (tx_len) {
        tx_sent += tud_cdc_write(tx + tx_sent, (uint32_t)(tx_len - tx_sent));
        tud_cdc_write_flush();
        if (tx_sent == tx_len) tx_len = tx_sent = 0;
    }
    /* Backpressure the receiver until the previous response has been queued. */
    unsigned budget = 128;
    while (!tx_len && budget-- && tud_cdc_available()) {
        char ch; tud_cdc_read(&ch, 1);
        int result = ew_line_feed(&input, ch);
        if (result < 0) reply(0, "line_invalid");
        else if (result > 0) command(input.data);
    }
    if (report_ms && ew_due(now, report_at)) {
        report_at = now + report_ms;
        if (!tx_len) report(now); else ++dropped;
    }
}
