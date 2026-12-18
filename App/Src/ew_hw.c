#include "ew_app.h"
#include "main.h"
#include "tusb.h"
#include "device/dcd.h"
#include "ew_sensors.h"
#include "ew_board_config.h"
#include "ew_mode.h"
#include "ew_profiles.h"
#include "ew_features.h"
#include "ew_ir.h"
#include "ew_oled.h"
#include "ew_power.h"
#if EW_ENABLE_PAW3205
#include "ew_paw.h"
static ew_paw_t paw;
#endif
extern I2C_HandleTypeDef hi2c1;
static ew_imu_t imu;
static uint32_t scroll_at;
static ew_buttons_t scroll_button;
extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim1;
static void gpio_config(GPIO_TypeDef *port, uint16_t pins, uint32_t mode, uint32_t pull) {
    GPIO_InitTypeDef g = {0}; g.Pin = pins; g.Mode = mode; g.Pull = pull;
    g.Speed = GPIO_SPEED_FREQ_HIGH; HAL_GPIO_Init(port, &g);
}
static const uint16_t rows[] = {GPIO_PIN_6, GPIO_PIN_7, GPIO_PIN_8, GPIO_PIN_9};
static ew_buttons_t buttons;
static uint8_t row;
static uint16_t matrix_raw;
static uint32_t scan_at;
static void matrix_task(uint32_t now) {
    if (!ew_due(now, scan_at)) return;
    scan_at = now + 1;
    unsigned cols = (!HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_4)) |
                    (!HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_5) << 1) |
                    (!HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_2) << 2) |
                    (!HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_10) << 3);
    matrix_raw = (uint16_t)((matrix_raw & ~(15u << (4*row))) | (cols << (4*row)));
    HAL_GPIO_WritePin(GPIOA, rows[row], GPIO_PIN_SET);
    if (++row == 4) {
        row = 0;
        ew_state.matrix_ghost = ew_matrix_ghost(matrix_raw);
        ew_state.buttons = ew_buttons_update(&buttons, matrix_raw, now);
    }
    HAL_GPIO_WritePin(GPIOA, rows[row], GPIO_PIN_RESET);
}
static ew_battery_t battery;
static ew_charger_t charger;
static uint32_t adc_at;
static bool adc_ready;
static ew_strain_t strain;
static bool adc_read(uint32_t channel, uint16_t *out) {
    ADC_ChannelConfTypeDef c = {0};
    c.Channel = channel; c.Rank = ADC_REGULAR_RANK_1;
    c.SamplingTime = ADC_SAMPLETIME_640CYCLES_5;
    c.SingleDiff = ADC_SINGLE_ENDED; c.OffsetNumber = ADC_OFFSET_NONE;
    if (HAL_ADC_ConfigChannel(&hadc1, &c) != HAL_OK || HAL_ADC_Start(&hadc1) != HAL_OK) return false;
    bool ok = HAL_ADC_PollForConversion(&hadc1, 2) == HAL_OK;
    if (ok) *out = (uint16_t)HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1); return ok;
}
/* Keep FSDEV powered but mask bus events while BC1.2 owns the PHY.
 * Otherwise an idle cable puts the transceiver in low power after 3 ms. */
static void usb_port_change(ew_port_t old, ew_port_t port) {
    static uint16_t bus_mask;
    if (old==port) return;
    if (port==EW_PORT_SETTLE) {
        tud_disconnect();
        bus_mask=USB->CNTR & 0xFF00u; /* TinyUSB interrupt enables */
        USB->CNTR=0;
        USB->ISTR=0;
        USB->BCDR=USB_BCDR_BCDEN;
    } else if (port==EW_PORT_PRIMARY) {
        USB->BCDR=USB_BCDR_BCDEN|USB_BCDR_PDEN;
    } else if (port==EW_PORT_GAP) {
        USB->BCDR=USB_BCDR_BCDEN;
    } else if (port==EW_PORT_SECONDARY) {
        USB->BCDR=USB_BCDR_BCDEN|USB_BCDR_SDEN;
    } else if (old!=EW_PORT_DATA && old!=EW_PORT_DEDICATED) {
        USB->BCDR=0;
        USB->ISTR=0;
        USB->CNTR=bus_mask;
        if (port!=EW_PORT_OFF) tud_connect();
    }
    if (port==EW_PORT_OFF) {
        /* No VBUS input on FSDEV. Clear mount, suspend and DTR on PGOOD loss. */
        tud_disconnect();
        dcd_event_bus_signal(0,DCD_EVENT_UNPLUGGED,false);
        ew_haptic_stop();
    }
}
static void battery_task(uint32_t now) {
    bool present=ew_hw_usb_present();
    ew_port_t old=charger.port;
    if (charger.present && !present) {
        ew_state.last_supply_ms=now-charger.attached_at;
        ew_state.last_bq[0]=ew_state.en1;
        ew_state.last_bq[1]=ew_state.en2;
        ew_state.last_bq[2]=ew_state.nce;
        ew_state.last_bq[3]=ew_state.pgood_n;
        ew_state.last_bq[4]=ew_state.chg_n;
    }
    uint16_t bcd=USB->BCDR;
    ew_usb_sample_t sample={
        .present=present, .connected=tud_connected(), .mounted=tud_mounted(),
        .suspended=tud_suspended(), .primary=(bcd&USB_BCDR_PDET)!=0,
        .proprietary=(bcd&USB_BCDR_PS2DET)!=0, .secondary=(bcd&USB_BCDR_SDET)!=0
    };
    ew_charger_update(&charger,now,sample);
    usb_port_change(old,charger.port);
    ew_state.usb_active=charger.configured;
    /* Break before make via USB100, never EN1=EN2=1 (standby). */
    if (!charger.ilim) HAL_GPIO_WritePin(GPIOD,BQ24075_EN2_Pin,GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB,BQ24075_EN1_Pin,charger.configured ? GPIO_PIN_SET : GPIO_PIN_RESET);
    if (charger.ilim) HAL_GPIO_WritePin(GPIOD,BQ24075_EN2_Pin,GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB,BQ24075_nCE_Pin,charger.charge ? GPIO_PIN_RESET : GPIO_PIN_SET);
    ew_state.en1 = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_4);
    ew_state.en2 = HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_1);
    ew_state.nce = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5);
    ew_state.pgood_n = !present;
    ew_state.chg_n = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_6);
    ew_state.charging=!ew_state.pgood_n && !ew_state.nce && !ew_state.chg_n;
    if (!ew_due(now, adc_at)) return;
    adc_at = now + 10;
    uint16_t ref, bat;
    ew_state.adc_valid = false;
    ew_state.battery_valid=false;
    if (!adc_ready || !adc_read(ADC_CHANNEL_VREFINT, &ref) || !ref || !adc_read(ADC_CHANNEL_9, &bat)) goto adc_failed;
    uint32_t vdda = __HAL_ADC_CALC_VREFANALOG_VOLTAGE(ref, ADC_RESOLUTION_12B);
    if (vdda < 1800 || vdda > 3600) goto adc_failed;
    ew_state.vdda_mv = (uint16_t)vdda;
    ew_state.battery_raw = bat;
    ew_state.battery_mv=ew_battery_sample(&battery,now,ew_battery_mv(bat,(uint16_t)vdda));
    ew_state.battery_percent=ew_battery_percent(ew_state.battery_mv);
    ew_state.battery_valid=true;
    const uint32_t channels[] = {ADC_CHANNEL_5, ADC_CHANNEL_6, ADC_CHANNEL_7, ADC_CHANNEL_8};
    uint16_t analog[4];
    for (unsigned i=0; i<4; ++i) if (!adc_read(channels[i], &analog[i])) goto adc_failed;
    for (unsigned i=0; i<4; ++i) ew_state.adc[i] = analog[i];
    uint16_t raw;
    if (!adc_read(ADC_CHANNEL_4, &raw)) goto adc_failed;
    ew_strain_push(&strain, raw);
    ew_state.strain_raw = ew_strain_mean(&strain);
    ew_state.strain_ready = strain.count == 32;
    ew_state.strain_mn = ew_strain_force(&strain);
    ew_state.adc_valid = true;
    return;
adc_failed:
    strain.count = strain.index = 0; strain.sum = 0;
    ew_state.strain_ready = false;
}
static bool bus_read(uint8_t address, uint8_t reg, uint8_t *data, uint16_t size) {
    return HAL_I2C_Mem_Read(&hi2c1, (uint16_t)(address << 1), reg, I2C_MEMADD_SIZE_8BIT, data, size, 3) == HAL_OK;
}
static bool bus_write(uint8_t address, uint8_t reg, uint8_t data) {
    return HAL_I2C_Mem_Write(&hi2c1, (uint16_t)(address << 1), reg, I2C_MEMADD_SIZE_8BIT, &data, 1, 3) == HAL_OK;
}
static uint32_t led_words[EW_LED_WORDS], led_at, led_started;
static volatile bool led_busy;
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *timer) {
    if (timer->Instance == TIM2) {
        HAL_TIM_PWM_Stop_DMA(timer, TIM_CHANNEL_1);
        __HAL_TIM_SET_COMPARE(timer, TIM_CHANNEL_1, 0);
        led_busy = false;
    }
}
static void led_task(uint32_t now) {
    if (led_busy && (uint32_t)(now-led_started) > 5) {
        HAL_TIM_PWM_Stop_DMA(&htim2, TIM_CHANNEL_1);
        __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 0);
        led_busy = false; ew_state.led_ok = false;
    }
    if (led_busy || !ew_due(now, led_at)) return;
    led_at = now+50;
    uint32_t colors[8];
    for (unsigned i=0;i<8;++i) colors[i]=ew_profile(ew_profile_slot)[EP_LEDS+i];
    ew_battery_colors(colors,now,&ew_state);
    /* Stage the load on USB-only starts. Keep the gauge visible at reduced
     * intensity on a supply that never enumerates. Scale all channels equally. */
    if (charger.present && !charger.configured) {
        unsigned sum=0;
        for (unsigned i=0;i<8;++i)
            sum+=(colors[i]&255)+((colors[i]>>8)&255)+((colors[i]>>16)&255);
        if (sum>96) for (unsigned i=0;i<8;++i) {
            uint32_t rgb=colors[i]; colors[i]=0;
            for (unsigned shift=0;shift<24;shift+=8)
                colors[i]|=(((rgb>>shift)&255)*96/sum)<<shift;
        }
    }
    ew_led_profile(led_words,colors);
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 0);
    led_started = now; led_busy = true;
    ew_state.led_ok = HAL_TIM_PWM_Start_DMA(&htim2, TIM_CHANNEL_1, led_words, EW_LED_WORDS) == HAL_OK;
    if (!ew_state.led_ok) led_busy = false;
}
static ew_motors_t motors;
static bool motor_ready;
static uint32_t motor_armed_at;
static void motor_enable(bool enable) {
    HAL_GPIO_WritePin(HAPTIC_nSLEEP_GPIO_Port,HAPTIC_nSLEEP_Pin,enable ? GPIO_PIN_SET : GPIO_PIN_RESET);
    ew_state.motor_enabled=enable;
    if (enable) HAL_Delay(1); /* DRV8833 tWAKE, PWM still at zero */
}
void ew_haptic_wake(void) {
    if (motor_ready && HAL_GPIO_ReadPin(GPIOC,HAPTIC_FAULT_Pin))
        ew_motor_feedback(&motors,HAL_GetTick(),false);
}
static void haptic_apply(void) {
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, ew_motor_ccr(ew_motor_scaled(motors.duty[0],ew_settings_live.word[EG_MOTOR_CAP]))); /* PB14 left */
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, ew_motor_ccr(ew_motor_scaled(motors.duty[1],ew_settings_live.word[EG_MOTOR_CAP]))); /* PB13 right */
    ew_state.feedback_active=motors.pulses!=0 || motors.startup==2;
    ew_state.motor_left = ew_motor_scaled(motors.duty[0],ew_settings_live.word[EG_MOTOR_CAP]);
    ew_state.motor_right = ew_motor_scaled(motors.duty[1],ew_settings_live.word[EG_MOTOR_CAP]);
    ew_state.motor_ccr_left=(uint16_t)__HAL_TIM_GET_COMPARE(&htim1,TIM_CHANNEL_2);
    ew_state.motor_ccr_right=(uint16_t)__HAL_TIM_GET_COMPARE(&htim1,TIM_CHANNEL_1);
    /* IDR samples the pad even in alternate-function mode. At 100% this
     * should stay high; at intermediate PWM duties it is only an instant. */
    ew_state.motor_pin_left=(uint8_t)HAL_GPIO_ReadPin(GPIOB,GPIO_PIN_14);
    ew_state.motor_pin_right=(uint8_t)HAL_GPIO_ReadPin(GPIOB,GPIO_PIN_13);
}
bool ew_haptic_run(unsigned side, uint32_t duration) {
    return ew_haptic_run_duty(side,duration,10);
}
bool ew_haptic_run_duty(unsigned side, uint32_t duration, unsigned duty) {
    bool ok = motor_ready && ew_state.motor_enabled && ew_state.usb_active && ew_motor_run_duty(&motors, side, duration, duty, HAL_GetTick(),
        tud_cdc_connected() && !tud_suspended(), !HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_12));
    haptic_apply(); return ok;
}
void ew_haptic_stop(void) { ew_motor_stop(&motors); haptic_apply(); ew_ir_stop(); }
void ew_haptic_startup_arm(void) {
    motor_armed_at=HAL_GetTick(); ew_motor_startup_arm(&motors);
}
static void haptic_task(uint32_t now) {
    ew_state.fault_n = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_12);
    bool sensors=ew_state.adc_valid && ew_state.imu_valid && ew_state.scroll_valid;
#if EW_ENABLE_PAW3205
    sensors=sensors && ew_state.paw_valid;
#endif
    /* Finish asynchronous bring-up; absent sensors/radio cannot block forever. */
    bool initialized=(sensors || (uint32_t)(now-motor_armed_at)>=1000) &&
        (!ew_mode_ble() || ew_state.ble_state>=2);
    if (charger.present && !charger.configured && now-motor_armed_at<1500) initialized=false;
    bool blocked=!motor_ready || !ew_state.motor_enabled || !ew_state.fault_n ||
        (charger.present && tud_suspended());
    bool automatic=ew_motor_startup_tick(&motors,now,initialized,blocked) ||
                   ew_motor_feedback_tick(&motors,now,blocked);
    ew_motor_tick(&motors,now,automatic || (ew_state.usb_active && tud_cdc_connected()),blocked);
    haptic_apply();
}
bool ew_strain_command(bool tare, uint32_t known_mn) {
    if (!ew_state.adc_valid) return false;
    bool ok = tare ? ew_strain_tare(&strain) : ew_strain_calibrate(&strain, known_mn);
    ew_state.strain_zero = strain.zero; ew_state.strain_scale = strain.scale;
    ew_state.strain_calibrated = strain.calibrated; ew_state.strain_tared = strain.tared;
    ew_state.strain_mn = ew_strain_force(&strain);
    return ok;
}
#if EW_ENABLE_PAW3205
static void delay_us(uint32_t us) {
    uint32_t start = DWT->CYCCNT, cycles = us*(SystemCoreClock/1000000);
    while ((uint32_t)(DWT->CYCCNT-start) < cycles) { __NOP(); }
}
static void paw_clock(bool high) { HAL_GPIO_WritePin(GPIOE, GPIO_PIN_4, high ? GPIO_PIN_SET : GPIO_PIN_RESET); }
static void paw_output(bool enable) {
    gpio_config(GPIOB, GPIO_PIN_1, enable ? GPIO_MODE_OUTPUT_PP : GPIO_MODE_INPUT, GPIO_PULLUP);
}
static void paw_data(bool high) { HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, high ? GPIO_PIN_SET : GPIO_PIN_RESET); }
static bool paw_sample(void) { return HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_SET; }
static uint8_t paw_read(uint8_t reg) {
    const ew_paw_bus_t bus = {paw_clock, paw_output, paw_data, paw_sample, delay_us};
    uint32_t mask = __get_PRIMASK(); __disable_irq();
    uint8_t value = ew_paw_read(&bus, reg);
    __set_PRIMASK(mask); return value;
}
static void paw_resync(void) { paw_output(false); paw_clock(false); delay_us(2); paw_clock(true); }
#endif
void ew_hw_init(void) {
    /* MX_APPE_Config needs the hardware reset flags for backup-domain setup. */
    __HAL_RCC_CLEAR_RESET_FLAGS();
    ew_ir_init(); ew_oled_wake();
    strain.zero=(int32_t)ew_settings_live.word[18]; strain.scale=(int32_t)ew_settings_live.word[19];
    strain.tared=(ew_settings_live.word[20]&1)!=0; strain.calibrated=(ew_settings_live.word[20]&2)!=0;
    ew_state.strain_zero=strain.zero; ew_state.strain_scale=strain.scale;
    ew_state.strain_tared=strain.tared; ew_state.strain_calibrated=strain.calibrated;
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0; DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6|GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_SET);
    gpio_config(GPIOA, GPIO_PIN_6|GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9, GPIO_MODE_OUTPUT_OD, GPIO_NOPULL);
    gpio_config(GPIOC, GPIO_PIN_4|GPIO_PIN_5, GPIO_MODE_INPUT, GPIO_PULLUP);
    gpio_config(GPIOB, GPIO_PIN_2|GPIO_PIN_10, GPIO_MODE_INPUT, GPIO_PULLUP);
    HAL_GPIO_WritePin(GPIOA, rows[0], GPIO_PIN_RESET);
    scan_at = HAL_GetTick() + 1;
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_1, GPIO_PIN_RESET);
    gpio_config(GPIOB, GPIO_PIN_6|GPIO_PIN_7, GPIO_MODE_INPUT, GPIO_PULLUP);
    hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
    hadc1.Init.NbrOfConversion = 1;
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    adc_ready = HAL_ADC_Init(&hadc1) == HAL_OK && HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED) == HAL_OK;
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_SET);
    adc_at = HAL_GetTick() + 10; /* allow switched potentiometer ground to settle */
    gpio_config(GPIOC, GPIO_PIN_1|GPIO_PIN_2, GPIO_MODE_INPUT, GPIO_PULLDOWN);
    imu.next = HAL_GetTick() + 20;
    scroll_at = HAL_GetTick() + 20;
    gpio_config(GPIOC, GPIO_PIN_13, GPIO_MODE_INPUT, GPIO_PULLUP);
#if EW_ENABLE_PAW3205
    gpio_config(GPIOB, GPIO_PIN_0, GPIO_MODE_INPUT, GPIO_PULLUP);
    paw_output(false); paw_clock(true); paw.next = HAL_GetTick()+50;
#else
    /* Leave the unpopulated sensor pads undriven; no reads or resync pulses. */
    gpio_config(GPIOB, GPIO_PIN_0|GPIO_PIN_1, GPIO_MODE_ANALOG, GPIO_NOPULL);
    gpio_config(GPIOE, GPIO_PIN_4, GPIO_MODE_ANALOG, GPIO_NOPULL);
    ew_state.paw_valid = false;
#endif
    gpio_config(GPIOC, GPIO_PIN_12, GPIO_MODE_INPUT, GPIO_PULLUP);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 0);
    motor_ready = HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1) == HAL_OK &&
                  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2) == HAL_OK;
    motor_enable(motor_ready);
}
void ew_hw_task(uint32_t now) {
    if (ew_state.power_state==2) return;
    matrix_task(now);
    battery_task(now);
    if (ew_timer_update(&ew_state.timer,ew_state.buttons,ew_state.matrix_ghost,now))
        ew_motor_feedback(&motors,now,true);
    haptic_task(now);
    led_task(now);
    ew_state.int1 = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_1);
    ew_state.int2 = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_2);
    ew_imu_task(&imu, &ew_state, now, bus_read, bus_write);
    ew_state.scroll_push_n = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13);
    ew_state.scroll_pressed = ew_buttons_update(&scroll_button, !ew_state.scroll_push_n, now) != 0;
    ew_scroll_task(&scroll_at, &ew_state, now, bus_read);
#if EW_ENABLE_PAW3205
    ew_state.paw_motion_n = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0);
    if (!ew_state.ir_busy) ew_paw_task(&paw, &ew_state, now, paw_read, paw_resync);
#endif
    ew_ir_task(now); ew_oled_task(now);
    haptic_task(HAL_GetTick()); /* re-check deadlines after bounded bus operations */
}
uint16_t ew_hw_boot_buttons(bool *ghost) {
    /* Scan and debounce before enumerating any USB/BLE profile. No sensor I/O. */
    uint32_t start=HAL_GetTick();
    while ((uint32_t)(HAL_GetTick()-start)<80) matrix_task(HAL_GetTick());
    *ghost=ew_state.matrix_ghost;
    return ew_state.buttons;
}


bool ew_hw_usb_present(void) { return HAL_GPIO_ReadPin(GPIOB,GPIO_PIN_7)==GPIO_PIN_RESET; }
static bool imu_wake_setup(void) {
    if (!ew_state.imu_valid) return false;
    uint8_t address=ew_state.imu_address, value=0;
    /* Stop gyro; keep RC oscillator running for MREG1 threshold access. */
    if (!bus_write(address,0x2B,0) || !bus_write(address,0x2D,0) ||
        !bus_write(address,0x27,0) || !bus_write(address,0x1F,0x10)) return false;
    HAL_Delay(1);
    if (!bus_read(address,0,&value,1) || !(value&8)) return false;
    if (!bus_write(address,0x79,0)) return false;
    for (unsigned axis=0;axis<3;++axis) {
        if (!bus_write(address,0x7A,(uint8_t)(0x4B+axis)) || !bus_write(address,0x7B,40)) return false;
        HAL_Delay(1); /* MREG writes need >=10 us before any register access. */
    }
    if (!bus_write(address,0x21,0x6A) || !bus_write(address,0x06,7) ||
        !bus_write(address,0x2C,7) || !bus_write(address,0x2E,0) ||
        !bus_write(address,0x27,0x08) || !bus_write(address,0x1F,2)) return false;
    HAL_Delay(1);
    /* 40/256 g per axis, two events versus the initial rest position.
     * Reject a single bump while still detecting a gradual pickup/tilt. */
    if (!bus_write(address,0x27,0x09)) return false;
    HAL_Delay(50);
    return bus_read(address,0x3B,&value,1); /* clear initial latched event */
}
void ew_hw_sleep_prepare(void) {
    motor_enable(false);
    ew_haptic_stop();
    uint32_t start=HAL_GetTick();
    while (led_busy && HAL_GetTick()-start<6) {}
    if (led_busy) { HAL_TIM_PWM_Stop_DMA(&htim2,TIM_CHANNEL_1); led_busy=false; }
    uint32_t black[8]={0}; ew_led_profile(led_words,black);
    __HAL_TIM_SET_COUNTER(&htim2,0); __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,0);
    led_busy=true; led_started=HAL_GetTick();
    ew_state.led_ok=HAL_TIM_PWM_Start_DMA(&htim2,TIM_CHANNEL_1,led_words,EW_LED_WORDS)==HAL_OK;
    if (!ew_state.led_ok) led_busy=false;
    start=HAL_GetTick(); while (led_busy && HAL_GetTick()-start<6) {}
    HAL_TIM_PWM_Stop_DMA(&htim2,TIM_CHANNEL_1); led_busy=false;
    __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,0);
    HAL_GPIO_WritePin(GPIOB,GPIO_PIN_13|GPIO_PIN_14,GPIO_PIN_RESET);
    gpio_config(GPIOB,GPIO_PIN_13|GPIO_PIN_14,GPIO_MODE_OUTPUT_PP,GPIO_NOPULL);
    __HAL_TIM_DISABLE(&htim1);
    HAL_GPIO_WritePin(GPIOB,GPIO_PIN_15,GPIO_PIN_RESET);
    HAL_ADC_Stop(&hadc1); HAL_ADC_DeInit(&hadc1); adc_ready=false; ew_state.adc_valid=false;
    ew_state.motion_wake_ready=imu_wake_setup(); ew_state.imu_valid=false;
    ew_state.paw_valid=false; ew_state.scroll_valid=false;
}
void ew_hw_sleep_restore(void) {
    HAL_GPIO_WritePin(GPIOA,GPIO_PIN_6|GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9,GPIO_PIN_SET);
    row=0; matrix_raw=0; buttons=(ew_buttons_t){0}; ew_state.buttons=0; ew_state.matrix_ghost=false;
    HAL_GPIO_WritePin(GPIOA,rows[0],GPIO_PIN_RESET); scan_at=HAL_GetTick()+1;
    HAL_GPIO_WritePin(GPIOB,GPIO_PIN_15,GPIO_PIN_SET);
    adc_ready=HAL_ADC_Init(&hadc1)==HAL_OK && HAL_ADCEx_Calibration_Start(&hadc1,ADC_SINGLE_ENDED)==HAL_OK;
    adc_at=HAL_GetTick()+10; strain.count=strain.index=0; strain.sum=0; ew_state.strain_ready=false;
    GPIO_InitTypeDef gpio={0}; gpio.Pin=GPIO_PIN_13|GPIO_PIN_14; gpio.Mode=GPIO_MODE_AF_PP;
    gpio.Alternate=GPIO_AF1_TIM1; gpio.Speed=GPIO_SPEED_FREQ_LOW; HAL_GPIO_Init(GPIOB,&gpio);
    htim1.Instance->EGR=TIM_EGR_UG; /* latch zero before enabling nSLEEP */
    __HAL_TIM_ENABLE(&htim1);
    motor_enable(motor_ready);
    battery.samples=0; ew_state.battery_valid=false;
    imu=(ew_imu_t){0}; imu.next=HAL_GetTick()+10;
    scroll_at=HAL_GetTick()+20; scroll_button=(ew_buttons_t){0}; ew_state.scroll_pressed=false;
#if EW_ENABLE_PAW3205
    paw.phase=0; paw.next=HAL_GetTick()+20;
#endif
    led_at=HAL_GetTick();
}
