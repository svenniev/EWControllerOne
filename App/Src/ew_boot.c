#include "main.h"
#include "ew_app.h"

void ew_boot_prepare(void) {
    /* ROM DFU can jump without restoring the flash vector mapping. Establish
     * CPU1 interrupt ownership before HAL starts SysTick or any peripheral. */
    __disable_irq();
    ew_state.reset_flags=RCC->CSR & 0xFE000000u;
    SysTick->CTRL=0;
    SysTick->VAL=0;
    for (unsigned i=0;i<sizeof(NVIC->ICER)/sizeof(NVIC->ICER[0]);++i) {
        NVIC->ICER[i]=0xFFFFFFFF;
        NVIC->ICPR[i]=0xFFFFFFFF;
    }
    SCB->ICSR=SCB_ICSR_PENDSTCLR_Msk|SCB_ICSR_PENDSVCLR_Msk;
    SCB->VTOR=FLASH_BASE;
    __DSB(); __ISB();
    __enable_irq();
}
