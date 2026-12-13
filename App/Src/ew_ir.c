#include "ew_ir.h"
#include "ew_features.h"
#include "ew_mode.h"
#include "main.h"
static DMA_HandleTypeDef dma_set, dma_clear;
static const uint32_t pin_set=GPIO_PIN_0, pin_clear=(uint32_t)GPIO_PIN_0<<16;
static uint16_t pulses[68];
static unsigned count, carrier_period;
static volatile unsigned pulse_index, remaining;
static volatile uint32_t gap_at;
static volatile bool frame_active;
static bool ready; static uint8_t held;
static uint32_t gap_ms, deadline, allowed_at;
static bool dma_init(DMA_HandleTypeDef *dma, DMA_Channel_TypeDef *channel, uint32_t request, const uint32_t *source) {
    dma->Instance=channel; dma->Init.Request=request; dma->Init.Direction=DMA_MEMORY_TO_PERIPH;
    dma->Init.PeriphInc=DMA_PINC_DISABLE; dma->Init.MemInc=DMA_MINC_DISABLE;
    dma->Init.PeriphDataAlignment=DMA_PDATAALIGN_WORD; dma->Init.MemDataAlignment=DMA_MDATAALIGN_WORD;
    dma->Init.Mode=DMA_CIRCULAR; dma->Init.Priority=DMA_PRIORITY_VERY_HIGH;
    return HAL_DMA_Init(dma)==HAL_OK && HAL_DMA_Start(dma,(uint32_t)source,(uint32_t)&GPIOD->BSRR,1)==HAL_OK;
}
static void carrier(bool on) {
    TIM16->CR1=0; TIM16->DIER=0;
    __HAL_DMA_DISABLE(&dma_set); __HAL_DMA_DISABLE(&dma_clear);
    GPIOD->BSRR=pin_clear;
    if (on) {
        TIM16->CNT=0; TIM16->ARR=carrier_period-1; TIM16->CCR1=carrier_period/3;
        TIM16->EGR=TIM_EGR_UG; TIM16->SR=0;
        __HAL_DMA_ENABLE(&dma_set); __HAL_DMA_ENABLE(&dma_clear);
        GPIOD->BSRR=pin_set; TIM16->DIER=TIM_DIER_UDE|TIM_DIER_CC1DE; TIM16->CR1=TIM_CR1_CEN;
    }
}
static void segment(void) {
    carrier(!(pulse_index&1));
    TIM17->CR1=0; TIM17->ARR=pulses[pulse_index]-1; TIM17->CNT=0;
    TIM17->EGR=TIM_EGR_UG; TIM17->SR=0; TIM17->DIER=TIM_DIER_UIE;
    TIM17->CR1=TIM_CR1_OPM|TIM_CR1_CEN;
}
void ew_ir_irq(void) {
    if (!(TIM17->SR&TIM_SR_UIF)) return;
    TIM17->SR=0; TIM17->DIER=0;
    if (!frame_active) { carrier(false); return; }
    if (++pulse_index<count) segment();
    else { carrier(false); frame_active=false; --remaining; gap_at=HAL_GetTick()+gap_ms; ++ew_state.ir_frames; }
}
void ew_ir_stop(void) {
    if (ready) { uint32_t mask=__get_PRIMASK(); __disable_irq(); TIM17->DIER=0; TIM17->CR1=0; carrier(false);
        frame_active=false; remaining=0; __set_PRIMASK(mask); }
    ew_state.ir_busy=false;
}
void ew_ir_init(void) {
    __HAL_RCC_TIM16_CLK_ENABLE(); __HAL_RCC_TIM17_CLK_ENABLE(); __HAL_RCC_DMA1_CLK_ENABLE(); __HAL_RCC_DMAMUX1_CLK_ENABLE();
    GPIO_InitTypeDef gpio={0}; gpio.Pin=GPIO_PIN_0; gpio.Mode=GPIO_MODE_OUTPUT_PP; gpio.Speed=GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_WritePin(GPIOD,GPIO_PIN_0,GPIO_PIN_RESET); HAL_GPIO_Init(GPIOD,&gpio);
    TIM16->CR1=0; TIM16->DIER=0; TIM16->CR2=0; TIM16->PSC=0; TIM16->RCR=0;
    TIM16->CCMR1=TIM_CCMR1_OC1M_1|TIM_CCMR1_OC1M_2; TIM16->CCER=TIM_CCER_CC1E;
    TIM17->CR1=0; TIM17->DIER=0; TIM17->PSC=63; TIM17->RCR=0;
    ready=dma_init(&dma_set,DMA1_Channel2,DMA_REQUEST_TIM16_UP,&pin_set) &&
          dma_init(&dma_clear,DMA1_Channel3,DMA_REQUEST_TIM16_CH1,&pin_clear);
    ew_state.ir_ready=ready;
    HAL_NVIC_SetPriority(TIM1_TRG_COM_TIM17_IRQn,1,0); HAL_NVIC_EnableIRQ(TIM1_TRG_COM_TIM17_IRQn);
}
void ew_ir_task(uint32_t now) {
    uint8_t chords=0; uint16_t buttons=ew_state.buttons;
    for (unsigned slot=0;slot<2;++slot) {
        uint16_t trigger=(uint16_t)(1u<<(slot ? 7 : 3));
        if ((buttons&EW_BUTTON_FUNCTION) && (buttons&trigger)) chords|=(uint8_t)(1u<<slot);
    }
    uint8_t rising=chords&~held; held=chords;
    if (ew_state.ir_busy) {
        if (ew_due(now,deadline) || (DMA1->ISR&(DMA_ISR_TEIF2|DMA_ISR_TEIF3))) { ew_ir_stop(); ++ew_state.ir_errors; return; }
        if (!frame_active) {
            if (!remaining) ew_state.ir_busy=false;
            else if (ew_due(now,gap_at)) { pulse_index=0; frame_active=true; segment(); }
        }
        return;
    }
    if (!ready || !rising || ew_state.matrix_ghost || !ew_due(now,allowed_at)) return;
    unsigned slot=(rising&1) ? 0 : 1; const uint32_t *config=ew_settings_live.word+EG_IR+slot*EW_IR_WORDS;
    count=ew_ir_encode(config,pulses); if (!count) return;
    carrier_period=(SystemCoreClock+config[EI_CARRIER]/2)/config[EI_CARRIER];
    remaining=config[EI_REPEATS]; gap_ms=config[EI_GAP_MS]; deadline=now+5000; allowed_at=now+1000;
    ew_state.ir_busy=true; pulse_index=0; frame_active=true; segment();
}
