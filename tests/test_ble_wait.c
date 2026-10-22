#include "main.h"
#include "ew_app.h"
#include "ew_ble.h"
#include "stm32_seq.h"
#include <assert.h>
#include <stdio.h>

ew_state_t ew_state;
static uint32_t tick, polls, response_at, response_event;
static unsigned ble_task_calls;
uint32_t HAL_GetTick(void) { return tick; }
void ew_app_task(void) {
    ++polls; ++tick;
    assert(polls<2000); /* An unconsumed response must not loop forever. */
    if (polls==response_at) UTIL_SEQ_SetEvt(response_event);
}
static void other_ble_task(void) { ++ble_task_calls; }
int main(void) {
    UTIL_SEQ_Init();
    UTIL_SEQ_RegTask(1,0,other_ble_task);
    UTIL_SEQ_SetTask(1,0);
    response_event=2;
    /* A response arriving before the waiter must be consumed immediately. */
    UTIL_SEQ_SetEvt(response_event);
    ew_ble_wait_evt(response_event);
    assert(polls==0 && ble_task_calls==0);
    /* The next wait must require a fresh response and service diagnostics. */
    response_at=4;
    ew_ble_wait_evt(response_event);
    assert(polls==4 && ble_task_calls==0 && ew_state.ble_error==0);
    /* An unrelated event cannot release the response wait. */
    UTIL_SEQ_SetEvt(4);
    response_at=polls+3;
    ew_ble_wait_evt(response_event);
    assert(polls==7);
    ew_ble_wait_evt(4);
    assert(polls==7);
    /* Delayed response: USB keeps running, timeout is visible, then recover. */
    response_at=polls+1002;
    ew_ble_wait_evt(response_event);
    assert(polls==1009 && ew_state.ble_error==255 && ew_state.ble_state==4);
    assert(ble_task_calls==0);
    UTIL_SEQ_Run(UTIL_SEQ_DEFAULT);
    assert(ble_task_calls==1);
    puts("BLE response waits preserve USB polling and consume sequencer events");
    return 0;
}
