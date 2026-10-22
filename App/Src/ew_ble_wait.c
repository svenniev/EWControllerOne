#include "main.h"
#include "ew_app.h"
#include "ew_ble.h"
#include "stm32_seq.h"

static uint32_t command_wait_started;

void ew_ble_wait_evt(uint32_t event) {
    command_wait_started=HAL_GetTick();
    /* WaitEvt establishes EvtWaited and consumes the response atomically.
     * IsEvtPend alone only sees events masked by an already active WaitEvt. */
    UTIL_SEQ_WaitEvt(event);
}

void UTIL_SEQ_EvtIdle(UTIL_SEQ_bm_t task, UTIL_SEQ_bm_t event) {
    (void)task; (void)event;
    /* Responses arrive in IPCC interrupts. Do not recurse into BLE tasks.
     * USB commands never call BLE APIs, so diagnostics remain available. */
    ew_app_task();
    if ((uint32_t)(HAL_GetTick()-command_wait_started)>1000) {
        ew_state.ble_error=0xFF; ew_state.ble_state=4;
    }
}
