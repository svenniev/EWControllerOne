/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32wbxx_hal.h"
#include "app_conf.h"
#include "app_entry.h"
#include "app_common.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define SCROLL_PUSH_Pin GPIO_PIN_13
#define SCROLL_PUSH_GPIO_Port GPIOC
#define GYRO_INT1_Pin GPIO_PIN_1
#define GYRO_INT1_GPIO_Port GPIOC
#define GYRO_INT2_Pin GPIO_PIN_2
#define GYRO_INT2_GPIO_Port GPIOC
#define ADC1_4_STGAUGE_Pin GPIO_PIN_3
#define ADC1_4_STGAUGE_GPIO_Port GPIOC
#define ADC1_5___JOY_X_Pin GPIO_PIN_0
#define ADC1_5___JOY_X_GPIO_Port GPIOA
#define ADC1_6_JOY_Y_Pin GPIO_PIN_1
#define ADC1_6_JOY_Y_GPIO_Port GPIOA
#define ADC1_7_Trigger_L_Pin GPIO_PIN_2
#define ADC1_7_Trigger_L_GPIO_Port GPIOA
#define ADC1_8_Trigger_R_Pin GPIO_PIN_3
#define ADC1_8_Trigger_R_GPIO_Port GPIOA
#define ADC1_9_V_BAT_Pin GPIO_PIN_4
#define ADC1_9_V_BAT_GPIO_Port GPIOA
#define TIM2_CH1_NeoPixel_Pin GPIO_PIN_5
#define TIM2_CH1_NeoPixel_GPIO_Port GPIOA
#define BTN_ROW0_Pin GPIO_PIN_6
#define BTN_ROW0_GPIO_Port GPIOA
#define BTN_ROW1_Pin GPIO_PIN_7
#define BTN_ROW1_GPIO_Port GPIOA
#define BTN_ROW2_Pin GPIO_PIN_8
#define BTN_ROW2_GPIO_Port GPIOA
#define BTN_ROW3_Pin GPIO_PIN_9
#define BTN_ROW3_GPIO_Port GPIOA
#define BTN_COL0_Pin GPIO_PIN_4
#define BTN_COL0_GPIO_Port GPIOC
#define BTN_COL1_Pin GPIO_PIN_5
#define BTN_COL1_GPIO_Port GPIOC
#define BTN_COL2_Pin GPIO_PIN_2
#define BTN_COL2_GPIO_Port GPIOB
#define BTN_COL3_Pin GPIO_PIN_10
#define BTN_COL3_GPIO_Port GPIOB
#define PAW_MOTION_Pin GPIO_PIN_0
#define PAW_MOTION_GPIO_Port GPIOB
#define PAW_SDIO_Pin GPIO_PIN_1
#define PAW_SDIO_GPIO_Port GPIOB
#define PAW_SCLK_Pin GPIO_PIN_4
#define PAW_SCLK_GPIO_Port GPIOE
#define TIM1_1N___HAPTIC_PWM_R_Pin GPIO_PIN_13
#define TIM1_1N___HAPTIC_PWM_R_GPIO_Port GPIOB
#define TIM1_2N___HAPTIC_PWM_L_Pin GPIO_PIN_14
#define TIM1_2N___HAPTIC_PWM_L_GPIO_Port GPIOB
#define ANALOG_EN_Pin GPIO_PIN_15
#define ANALOG_EN_GPIO_Port GPIOB
#define HAPTIC_nSLEEP_Pin GPIO_PIN_6
#define HAPTIC_nSLEEP_GPIO_Port GPIOC
#define HAPTIC_FAULT_Pin GPIO_PIN_12
#define HAPTIC_FAULT_GPIO_Port GPIOC
#define IR_TX_Pin GPIO_PIN_0
#define IR_TX_GPIO_Port GPIOD
#define BQ24075_EN2_Pin GPIO_PIN_1
#define BQ24075_EN2_GPIO_Port GPIOD
#define BQ24075_EN1_Pin GPIO_PIN_4
#define BQ24075_EN1_GPIO_Port GPIOB
#define BQ24075_nCE_Pin GPIO_PIN_5
#define BQ24075_nCE_GPIO_Port GPIOB
#define BQ24075_CHG_Pin GPIO_PIN_6
#define BQ24075_CHG_GPIO_Port GPIOB
#define BQ24075_PGOOD_Pin GPIO_PIN_7
#define BQ24075_PGOOD_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
