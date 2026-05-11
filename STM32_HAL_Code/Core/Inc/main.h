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
#include "stm32f1xx_hal.h"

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

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define LED1_Pin GPIO_PIN_13
#define LED1_GPIO_Port GPIOC

/* USER CODE BEGIN Private defines */

// 系统运行模式定义
typedef enum {
    MODE_SLEEP = 0,     // 睡眠模式 - 等待唤醒
    MODE_ACTIVE = 1,     // 激活模式 - 采集并发送数据
    MODE_SAFE_DEBUG = 2  // 安全调试模式 - 禁用睡眠
} SystemMode_t;

// 唤醒命令定义
#define CMD_WAKEUP      0x01    // 唤醒命令
#define CMD_SLEEP       0x02    // 进入睡眠命令
#define CMD_GET_DATA    0x03    // 请求数据命令

// 安全保护相关定义
#define SAFE_MODE_KEY_PIN       GPIO_PIN_0   // PA0 作为安全模式检测引脚
#define SAFE_MODE_KEY_PORT      GPIOA
#define SAFE_MODE_DELAY_MS      5000         // 进入睡眠前的安全延时 (5秒)
#define BOOT_CHECK_TIME_MS      3000         // 启动检测时间 (3秒)

// 调试保护: 通过检查 DBGMCU 寄存器判断是否有调试器连接
#define IS_DEBUGGER_ATTACHED()  ((DBGMCU->CR) & (DBGMCU_CR_DBG_SLEEP | DBGMCU_CR_DBG_STOP | DBGMCU_CR_DBG_STANDBY))

extern volatile SystemMode_t g_systemMode;
extern volatile uint8_t g_wakeupFlag;
extern volatile uint32_t g_activeTimeout;
extern volatile uint8_t g_safeModeEnabled;
extern volatile uint8_t g_uartRxBuffer;
extern volatile uint8_t g_uartRxReady;

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
