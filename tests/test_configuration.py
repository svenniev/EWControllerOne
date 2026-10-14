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

    def test_timer_polarity_and_ioc(self):
        main = (ROOT / 'Core/Src/main.c').read_text()
        timer = main[main.index('static void MX_TIM1_Init(void)\n{'):main.index('static void MX_TIM2_Init(void)\n{')]
        self.assertIn('htim1.Init.Period = 3199', timer)
        self.assertIn('sConfigOC.OCNPolarity = TIM_OCNPOLARITY_LOW', timer)
        ioc = (ROOT / 'CubeMX.ioc').read_text()
        for setting in ['TIM1.Period=3199', 'TIM1.OCNPolarity_1=TIM_OCNPOLARITY_LOW',
                        'TIM1.OCNPolarity_2=TIM_OCNPOLARITY_LOW', 'PB5.PinState=GPIO_PIN_SET',
                        'RCC.PLLSource=RCC_PLLSOURCE_HSE', 'RCC.PLLM=RCC_PLLM_DIV8']:
            self.assertIn(setting, ioc)

if __name__ == '__main__':
    unittest.main()
