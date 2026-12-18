#include "ew_power.h"
#include "ew_features.h"
#include "ew_ble.h"
#include "ew_mode.h"
#include "ew_oled.h"
#include "ew_ir.h"
#include "main.h"
#include "stm32_lpm_if.h"
#include "tusb.h"
static ew_activity_t activity;
static uint32_t preparing_at;
static volatile uint8_t wake_flags;
#define WAKE_PINS (GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_7|GPIO_PIN_10|GPIO_PIN_13)
static void input(GPIO_TypeDef *port,uint16_t pins,uint32_t mode,uint32_t pull) {
    GPIO_InitTypeDef gpio={0}; gpio.Pin=pins; gpio.Mode=mode; gpio.Pull=pull; HAL_GPIO_Init(port,&gpio);
}
void ew_power_exti(uint16_t pin) {
    if (!ew_state.power_state) return;
    if (pin==GPIO_PIN_1) wake_flags|=2;
    else if (pin==GPIO_PIN_7) wake_flags|=4;
    else wake_flags|=1;
}
static void wake_inputs(bool enable) {
    EXTI->IMR1&=~(uint32_t)WAKE_PINS;
    if (enable) {
        __HAL_GPIO_EXTI_CLEAR_IT(WAKE_PINS);
        input(GPIOC,GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_13,GPIO_MODE_IT_FALLING,GPIO_PULLUP);
        input(GPIOB,GPIO_PIN_2|GPIO_PIN_10,GPIO_MODE_IT_FALLING,GPIO_PULLUP);
        input(GPIOB,GPIO_PIN_7,GPIO_MODE_IT_FALLING,GPIO_PULLUP);
        if (ew_state.motion_wake_ready) input(GPIOC,GPIO_PIN_1,GPIO_MODE_IT_RISING,GPIO_PULLDOWN);
        IRQn_Type irqs[]={EXTI1_IRQn,EXTI2_IRQn,EXTI4_IRQn,EXTI9_5_IRQn,EXTI15_10_IRQn};
        for (unsigned i=0;i<5;++i) { HAL_NVIC_SetPriority(irqs[i],2,0); HAL_NVIC_EnableIRQ(irqs[i]); }
        HAL_GPIO_WritePin(GPIOA,GPIO_PIN_6|GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9,GPIO_PIN_RESET);
    } else {
        input(GPIOC,GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_13,GPIO_MODE_INPUT,GPIO_PULLUP);
        input(GPIOB,GPIO_PIN_2|GPIO_PIN_10|GPIO_PIN_7,GPIO_MODE_INPUT,GPIO_PULLUP);
        input(GPIOC,GPIO_PIN_1,GPIO_MODE_INPUT,GPIO_PULLDOWN);
        __HAL_GPIO_EXTI_CLEAR_IT(WAKE_PINS);
    }
}
static bool button_down(void) {
    return !(GPIOC->IDR&GPIO_PIN_13) || !(GPIOC->IDR&GPIO_PIN_4) || !(GPIOC->IDR&GPIO_PIN_5) ||
           !(GPIOB->IDR&GPIO_PIN_2) || !(GPIOB->IDR&GPIO_PIN_10);
}
static void wait_bits(volatile uint32_t *reg,uint32_t mask,uint32_t value) {
    unsigned budget=4000000;
    while ((*reg&mask)!=value) if (!--budget) NVIC_SystemReset();
}
void ew_power_clock_restore(void) {
    /* Called with RCC semaphore owned and IRQs masked by ST's STOP2 exit. */
    __HAL_FLASH_SET_LATENCY(FLASH_LATENCY_3);
    RCC->CR|=RCC_CR_HSEON; wait_bits(&RCC->CR,RCC_CR_HSERDY,RCC_CR_HSERDY);
    RCC->CR|=RCC_CR_PLLON; wait_bits(&RCC->CR,RCC_CR_PLLRDY,RCC_CR_PLLRDY);
    RCC->CR|=RCC_CR_PLLSAI1ON; wait_bits(&RCC->CR,RCC_CR_PLLSAI1RDY,RCC_CR_PLLSAI1RDY);
    MODIFY_REG(RCC->CFGR,RCC_CFGR_SW,RCC_SYSCLKSOURCE_PLLCLK);
    wait_bits(&RCC->CFGR,RCC_CFGR_SWS,RCC_SYSCLKSOURCE_STATUS_PLLCLK);
    SystemCoreClock=64000000;
    SCB->SCR&=~SCB_SCR_SLEEPDEEP_Msk;
}
void ew_power_task(void) {
    uint32_t now=HAL_GetTick();
    /* No dedicated USB VBUS pin: mounted can remain stale after unplug. */
    bool usb=ew_hw_usb_present();
    if (ew_state.power_state!=2) {
        /* Apply the same gates during asynchronous BLE disconnect. */
        bool due=ew_sleep_due(&activity,&ew_state,now,ew_settings_live.word[EG_SLEEP_SECONDS],usb);
        if (!ew_state.power_state) {
            if (!due) return;
            ew_state.power_state=1; preparing_at=now; wake_flags=0; ew_haptic_stop();
        } else if (!due || now-preparing_at>=3000) {
            ew_ble_sleep(false); ew_state.power_state=0;
            if (due) { activity.last=now; ew_state.idle_ms=0; } /* radio timeout, retry later */
            return;
        }
        if (!ew_ble_sleep(true)) return; /* finish disconnect and radio DB work first */
        ew_hw_sleep_prepare(); ew_oled_sleep(); wake_inputs(true);
        ew_state.power_state=2; ++ew_state.sleep_count;
    }
    if (button_down()) wake_flags|=1;
    if (ew_state.motion_wake_ready && HAL_GPIO_ReadPin(GPIOC,GPIO_PIN_1)) wake_flags|=2;
    if (ew_hw_usb_present()) wake_flags|=4;
    if (wake_flags) {
        ew_state.wake_reason=wake_flags; ++ew_state.wake_count;
        wake_inputs(false); ew_hw_sleep_restore(); ew_oled_wake();
        ew_state.power_state=0; activity.initialized=false; ew_state.idle_ms=0;
        ew_haptic_wake(); ew_ble_sleep(false); return;
    }
    uint32_t mask=__get_PRIMASK(); __disable_irq();
    if (!wake_flags) { PWR_EnterStopMode(); PWR_ExitStopMode(); }
    __set_PRIMASK(mask);
}
