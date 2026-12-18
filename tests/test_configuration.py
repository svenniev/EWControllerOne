import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]

class ClockTests(unittest.TestCase):
    def test_clock_tree(self):
        main = (ROOT / 'Core/Src/main.c').read_text()
        self.assertIn('RCC_PLLSOURCE_HSE', main)
        self.assertIn('RCC_PLLM_DIV8', main)
        self.assertIn('PLLN = 32', main)
        self.assertIn('PLLSAI1.PLLN = 24', main)
        self.assertEqual(32_000_000 // 8 * 32 // 2, 64_000_000)
        self.assertEqual(32_000_000 // 8 * 24 // 2, 48_000_000)
        self.assertIn('RCC_LSE_ON', main)

class AnalogTests(unittest.TestCase):
    def test_adc_channels_and_settling(self):
        hw = (ROOT / 'App/Src/ew_hw.c').read_text()
        self.assertIn('ADC_CHANNEL_5, ADC_CHANNEL_6, ADC_CHANNEL_7, ADC_CHANNEL_8', hw)
        self.assertIn('ADC_CHANNEL_9', hw)
        self.assertIn('ADC_CHANNEL_VREFINT', hw)
        self.assertIn('ADC_SAMPLETIME_640CYCLES_5', hw)
        self.assertIn('HAL_ADCEx_Calibration_Start', hw)
        self.assertIn('HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_SET)', hw)

class RegenerationTests(unittest.TestCase):
    def test_profile_flash_is_reserved_and_recovery_hook_survives(self):
        linker = (ROOT / 'stm32wb55xx_flash_cm4.ld').read_text()
        self.assertIn('LENGTH = 480K', linker)
        flash = (ROOT / 'App/Src/ew_settings_flash.c').read_text()
        self.assertIn('PWR_CR4_C2BOOT', flash)
        self.assertIn('CFG_HW_FLASH_SEMID', flash)
        self.assertIn('ew_mode!=EW_MODE_DIAGNOSTIC', flash)
        irq = (ROOT / 'Core/Src/stm32wbxx_it.c').read_text()
        block = irq.split('/* USER CODE BEGIN NonMaskableInt_IRQn 0 */')[1].split('/* USER CODE END NonMaskableInt_IRQn 0 */')[0]
        self.assertIn('ew_settings_ecc_nmi()', block)

    def test_dfu_handoff_restores_flash_interrupts_before_hal(self):
        main = (ROOT / 'Core/Src/main.c').read_text()
        boot = (ROOT / 'App/Src/ew_boot.c').read_text()
        self.assertLess(main.index('ew_boot_prepare();'), main.index('HAL_Init();'))
        self.assertIn('SCB->VTOR=FLASH_BASE', boot)
        self.assertLess(boot.index('SCB->VTOR=FLASH_BASE'), boot.index('__enable_irq()'))
        self.assertIn('USER_VECT_TAB_ADDRESS', (ROOT / 'CMakeLists.txt').read_text())

    def test_usb_clock_is_reserved_before_cpu2_start(self):
        main = (ROOT / 'Core/Src/main.c').read_text()
        usb = (ROOT / 'App/Src/ew_usb.c').read_text()
        self.assertLess(main.index('ew_usb_claim_clock();'), main.index('PeriphCommonClock_Config();'))
        self.assertLess(main.index('ew_usb_claim_clock();'), main.index('MX_APPE_Init();'))
        self.assertIn('HAL_HSEM_FastTake(CFG_HW_CLK48_CONFIG_SEMID)', usb)
        self.assertNotIn('HAL_HSEM_Release(CFG_HW_CLK48_CONFIG_SEMID', usb)

    def test_ble_peripheral_init_is_not_bypassed(self):
        main = (ROOT / 'Core/Src/main.c').read_text()
        for peripheral in ('IPCC', 'RTC'):
            block = main.split(f'/* USER CODE BEGIN {peripheral}_Init 0 */')[1].split(f'/* USER CODE END {peripheral}_Init 0 */')[0]
            self.assertNotIn('return;', block)
        self.assertNotIn('#define MX_APPE_Init()', main)
        self.assertNotIn('#define MX_APPE_Process()', main)

    def test_led_dma_feeds_fixed_timer_register(self):
        # The waveform source must advance; CCR1 must remain the destination.
        # Reversing direction with MINC enabled advances through timer registers.
        msp = (ROOT / 'Core/Src/stm32wbxx_hal_msp.c').read_text()
        ioc = (ROOT / 'CubeMX.ioc').read_text()
        expected = {
            'Direction': 'DMA_MEMORY_TO_PERIPH',
            'PeriphInc': 'DMA_PINC_DISABLE',
            'MemInc': 'DMA_MINC_ENABLE',
            'PeriphDataAlignment': 'DMA_PDATAALIGN_WORD',
            'MemDataAlignment': 'DMA_MDATAALIGN_WORD',
            'Mode': 'DMA_NORMAL',
        }
        for field, value in expected.items():
            with self.subTest(field=field):
                self.assertIn(f'hdma_tim2_ch1.Init.{field} = {value};', msp)
                self.assertIn(f'Dma.TIM2_CH1.1.{field}={value}', ioc)

    def test_sleep_power_and_ir_resources(self):
        power = (ROOT / 'App/Src/ew_power.c').read_text()
        self.assertIn('bool usb=ew_hw_usb_present();', power)
        self.assertIn('PWR_EnterStopMode(); PWR_ExitStopMode();', power)
        lowpower = (ROOT / 'Core/Src/stm32_lpm_if.c').read_text()
        for suffix in ('1', '2'):
            block = lowpower.split(f'/* USER CODE BEGIN ExitLowPower_{suffix} */')[1].split(f'/* USER CODE END ExitLowPower_{suffix} */')[0]
            self.assertIn('ew_power_clock_restore()', block)
        ioc = (ROOT / 'CubeMX.ioc').read_text()
        self.assertIn('Dma.TIM16_UP.2.Instance=DMA1_Channel2', ioc)
        self.assertIn('Dma.TIM16_CH1.3.Instance=DMA1_Channel3', ioc)
        self.assertIn('TIM17.Prescaler=63', ioc)

    def test_motor_gate_is_low_before_output_and_not_analog(self):
        main = (ROOT / 'Core/Src/main.c').read_text()
        ioc = (ROOT / 'CubeMX.ioc').read_text()
        self.assertIn('PC6.Signal=GPIO_Output', ioc)
        self.assertIn('PC6.GPIO_Label=HAPTIC_nSLEEP', ioc)
        self.assertIn('PC6.PinState=GPIO_PIN_RESET', ioc)
        self.assertLess(main.index('HAPTIC_nSLEEP_Pin, GPIO_PIN_RESET'),
                        main.index('HAL_GPIO_Init(HAPTIC_nSLEEP_GPIO_Port'))
        self.assertNotIn('PC0 PC6 PC10 PC11', main)

    def test_timer_polarity_and_ioc(self):
        main = (ROOT / 'Core/Src/main.c').read_text()
        timer = main[main.index('static void MX_TIM1_Init(void)\n{'):main.index('static void MX_TIM2_Init(void)\n{')]
        self.assertIn('htim1.Init.Period = 3199', timer)
        self.assertIn('sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH', timer)
        ioc = (ROOT / 'CubeMX.ioc').read_text()
        for setting in ['TIM1.Period=3199', 'TIM1.OCNPolarity_1=TIM_OCNPOLARITY_HIGH',
                        'TIM1.OCNPolarity_2=TIM_OCNPOLARITY_HIGH', 'PB5.PinState=GPIO_PIN_SET',
                        'RCC.PLLSource=RCC_PLLSOURCE_HSE', 'RCC.PLLM=RCC_PLLM_DIV8']:
            self.assertIn(setting, ioc)

if __name__ == '__main__':
    unittest.main()
