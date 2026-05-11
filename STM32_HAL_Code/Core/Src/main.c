/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "oled.h"
#include "dht11.h"
#include "scheduler.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart3;

/* USER CODE BEGIN PV */
static uint32_t adc_value_pa1 = 0;
static DHT11_Data dht11_data;
static uint8_t dht11_data_valid = 0;
static uint32_t send_count = 0;  // 发送计数器

// 睡眠/唤醒相关变量
volatile SystemMode_t g_systemMode = MODE_ACTIVE;  // 默认激活模式，更安全
volatile uint8_t g_wakeupFlag = 0;
volatile uint32_t g_activeTimeout = 0;
volatile uint8_t g_safeModeEnabled = 0;  // 安全模式标志
static uint8_t uart_rx_buffer[16];
static uint8_t uart_rx_index = 0;

// 数据采集完成标志
static uint8_t dataCollectionDone = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART3_UART_Init(void);
/* USER CODE BEGIN PFP */
void Task_ADC_Read(void);
void Task_DHT11_Read(void);
void Task_OLED_Update(void);
void Task_LED_Control(void);
void Task_ESP32_Send(void);

// 睡眠/唤醒相关函数
void EnterSleepMode(void);
void ExitSleepMode(void);
void ProcessUartCommand(uint8_t cmd);
void CollectAndSendData(void);

// 安全保护函数
uint8_t CheckSafeModeKey(void);
uint8_t CheckDebuggerAttached(void);
void SafeModeDelay(uint32_t ms);
void EnterSleepModeSafe(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  // 启用 DWT 周期计数器，用于精确延时
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_USART3_UART_Init();
  /* USER CODE BEGIN 2 */
  SCH_Init();
  OLED_Init();
  DHT11_Init();
  
  // 启用 UART 接收中断
  HAL_UART_Receive_IT(&huart3, &uart_rx_buffer[0], 1);
  
  // ========== 安全模式检测 ==========
  // 检测是否按住安全模式按键 (PA0 接地)
  if(CheckSafeModeKey()) {
    g_safeModeEnabled = 1;
    g_systemMode = MODE_SAFE_DEBUG;
    OLED_Clear();
    OLED_ShowString(0, 0, "SAFE MODE!");
    OLED_ShowString(0, 16, "Sleep Disabled");
    OLED_Update();
    HAL_Delay(2000);  // 显示 2 秒
  }
  // 检测是否有调试器连接
  else if(CheckDebuggerAttached()) {
    g_safeModeEnabled = 1;
    g_systemMode = MODE_SAFE_DEBUG;
    OLED_Clear();
    OLED_ShowString(0, 0, "DEBUG MODE!");
    OLED_ShowString(0, 16, "Sleep Disabled");
    OLED_Update();
    HAL_Delay(2000);
  }
  else {
    // 正常启动，进入激活模式
    g_systemMode = MODE_ACTIVE;
    g_wakeupFlag = 0;
    
    OLED_Clear();
    OLED_ShowString(0, 0, "System Active");
    OLED_ShowString(0, 16, "Auto-sleep:30s");
    OLED_Update();
    HAL_Delay(1000);
    
    // 启动任务调度
    HAL_TIM_Base_Start_IT(&htim2);
    
    // 添加任务
    SCH_AddTask(Task_ADC_Read, 100);
    SCH_AddTask(Task_DHT11_Read, 2000);
    SCH_AddTask(Task_OLED_Update, 200);
    SCH_AddTask(Task_LED_Control, 100);
    SCH_AddTask(Task_ESP32_Send, 5000);
  }
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // 处理UART接收到的数据（在主循环中处理，避免中断中执行耗时操作）
    if(g_uartRxReady) {
      g_uartRxReady = 0;
      ProcessUartCommand(g_uartRxBuffer);
    }
    
    // 检查唤醒标志
    if(g_wakeupFlag && g_systemMode == MODE_SLEEP) {
      g_wakeupFlag = 0;
      ExitSleepMode();
    }
    
    // 激活模式下的处理
    if(g_systemMode == MODE_ACTIVE) {
      SCH_Dispatch();
      DHT11_Process();
      
      if(DHT11_IsDataReady()) {
        DHT11_GetData(&dht11_data);
        dht11_data_valid = 1;
      }
      
      if(DHT11_GetState() == DHT11_STATE_ERROR) {
        dht11_data_valid = 0;
      }
      
      // 检查激活超时 (30秒后自动进入睡眠)
      // 只有在非安全模式下才进入睡眠
      if(!g_safeModeEnabled && g_activeTimeout > 30000) {
        EnterSleepModeSafe();  // 使用安全版本进入睡眠
      }
    }
    else if(g_systemMode == MODE_SLEEP) {
      // 睡眠模式：进入低功耗状态
      // 使用 STOP 模式，CPU和外设时钟都停止，功耗更低
      // 通过PA2外部中断唤醒
      HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI);
      
      // 唤醒后重新配置系统时钟（STOP模式会关闭HSE/HSI）
      SystemClock_Config();
      
      // 重新初始化串口，确保波特率正确
      MX_USART3_UART_Init();
      
      // 重新启动 UART 接收中断
      HAL_UART_Receive_IT(&huart3, &uart_rx_buffer[0], 1);
      
      // 恢复Systick（STOP模式会停止Systick）
      HAL_ResumeTick();
      
      // 发送调试信息：已从STOP模式唤醒
      uint8_t wakeMsg[] = "WAKEUP_FROM_STOP\r\n";
      HAL_UART_Transmit(&huart3, wakeMsg, sizeof(wakeMsg)-1, 100);
      
      // 检查是否是GPIO唤醒（外部中断唤醒）
      if(g_wakeupFlag) {
        g_wakeupFlag = 0;
        ExitSleepMode();
      }
    }
    // MODE_SAFE_DEBUG: 安全调试模式，不进入睡眠，正常运行
  /* USER CODE END 3 */
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL16;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 63;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART3_UART_Init(void)
{

  /* USER CODE BEGIN USART3_Init 0 */

  /* USER CODE END USART3_Init 0 */

  /* USER CODE BEGIN USART3_Init 1 */

  /* USER CODE END USART3_Init 1 */
  huart3.Instance = USART3;
  huart3.Init.BaudRate = 115200;
  huart3.Init.WordLength = UART_WORDLENGTH_8B;
  huart3.Init.StopBits = UART_STOPBITS_1;
  huart3.Init.Parity = UART_PARITY_NONE;
  huart3.Init.Mode = UART_MODE_TX_RX;
  huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart3.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart3) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART3_Init 2 */
  // 启用 UART 接收中断
  __HAL_UART_ENABLE_IT(&huart3, UART_IT_RXNE);
  /* USER CODE END USART3_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_12, GPIO_PIN_SET);

  /*Configure GPIO pin : LED1_Pin */
  GPIO_InitStruct.Pin = LED1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PA2 */
  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PB0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : PB12 */
  GPIO_InitStruct.Pin = GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI2_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI2_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */
  // PB10 和 PB11 由 HAL_UART_MspInit 在 MX_USART3_UART_Init 中配置
  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void Task_ADC_Read(void)
{
  uint32_t sum = 0;
  uint8_t i;
  
  for(i = 0; i < 10; i++) {
    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, 100);
    sum += HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);
  }
  
  adc_value_pa1 = sum / 10;
}

void Task_DHT11_Read(void)
{
  DHT11_StartRead();
}

void Task_OLED_Update(void)
{
  static uint8_t firstRun = 1;

  if(firstRun) {
    OLED_Clear();
    OLED_ShowString(0, 0, "ADC:");
    OLED_ShowString(0, 8, "T:");
    OLED_ShowString(40, 8, "C");
    OLED_ShowString(64, 8, "H:");
    OLED_ShowString(120, 8, "%");
    firstRun = 0;
  }

  OLED_ClearArea(32, 0, 40, 8);
  OLED_ShowNum(32, 0, adc_value_pa1, 4);

  if(dht11_data_valid) {
    OLED_ClearArea(16, 8, 16, 8);
    OLED_ShowNum(16, 8, dht11_data.temperature, 2);
    OLED_ClearArea(80, 8, 24, 8);
    OLED_ShowNum(80, 8, dht11_data.humidity, 3);
  } else {
    OLED_ClearArea(16, 8, 24, 8);
    OLED_ShowString(16, 8, "--");
    OLED_ClearArea(80, 8, 24, 8);
    OLED_ShowString(80, 8, "---");
  }

  OLED_Update();
}

void Task_LED_Control(void)
{
  if(adc_value_pa1 < 2000) {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET);
  } else {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_RESET);
  }
}

void Task_ESP32_Send(void)
{
  char jsonMsg[128];
  int temp = 0;
  int hum = 0;
  
  // 如果温湿度数据有效，使用实际值
  if (dht11_data_valid) {
    temp = dht11_data.temperature;
    hum = dht11_data.humidity;
  }
  
  // 构建标准 JSON 格式的数据（包含 ADC 和温湿度）
  int len = snprintf(jsonMsg, sizeof(jsonMsg), 
    "{\"adc\":%lu,\"temperature\":%d,\"humidity\":%d}\r\n",
    adc_value_pa1, temp, hum);
  
  if (len > 0 && len < sizeof(jsonMsg)) {
    // 发送 JSON 数据到 ESP32 (USART3 - PB10/PB11)
    HAL_UART_Transmit(&huart3, (uint8_t*)jsonMsg, len, 100);
  }
  
  // LED 闪烁指示发送成功
  HAL_GPIO_TogglePin(LED1_GPIO_Port, LED1_Pin);
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if(htim->Instance == TIM2) {
    if(g_systemMode == MODE_ACTIVE) {
      SCH_Update();
      g_activeTimeout++;  // 每次1ms，30000次即30s
    }
  }
}

/**
  * @brief  检测安全模式按键 (PA0)
  * @retval 1: 按键被按下 (进入安全模式), 0: 正常模式
  */
uint8_t CheckSafeModeKey(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  
  // 配置 PA0 为输入，上拉
  __HAL_RCC_GPIOA_CLK_ENABLE();
  GPIO_InitStruct.Pin = SAFE_MODE_KEY_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(SAFE_MODE_KEY_PORT, &GPIO_InitStruct);
  
  // 延时消抖
  HAL_Delay(50);
  
  // 读取按键状态 (低电平表示按下)
  uint8_t keyPressed = (HAL_GPIO_ReadPin(SAFE_MODE_KEY_PORT, SAFE_MODE_KEY_PIN) == GPIO_PIN_RESET);
  
  // 如果按键被按下，等待释放
  if(keyPressed) {
    uint32_t timeout = BOOT_CHECK_TIME_MS;
    while(HAL_GPIO_ReadPin(SAFE_MODE_KEY_PORT, SAFE_MODE_KEY_PIN) == GPIO_PIN_RESET) {
      HAL_Delay(10);
      timeout -= 10;
      if(timeout == 0) break;  // 超时退出
    }
  }
  
  return keyPressed;
}

/**
  * @brief  检测是否有调试器连接
  * @retval 1: 有调试器连接, 0: 无调试器
  */
uint8_t CheckDebuggerAttached(void)
{
  // 检查 DBGMCU_CR 寄存器的调试位
  // 如果调试器连接，这些位通常会被设置
  return ((DBGMCU->CR) & DBGMCU_CR_DBG_STOP) ? 1 : 0;
}

/**
  * @brief  安全延时函数 - 延时期间可被调试器打断
  * @param  ms: 延时毫秒数
  * @retval None
  */
void SafeModeDelay(uint32_t ms)
{
  uint32_t start = HAL_GetTick();
  OLED_Clear();
  OLED_ShowString(0, 0, "Enter sleep in:");
  
  while((HAL_GetTick() - start) < ms) {
    uint32_t elapsed = HAL_GetTick() - start;
    uint32_t remaining = (ms > elapsed) ? ((ms - elapsed) / 1000) : 0;
    OLED_ClearArea(0, 16, 64, 8);
    OLED_ShowNum(0, 16, remaining, 2);
    OLED_ShowString(24, 16, "s");
    OLED_Update();
    
    // 使用短延时并检查唤醒标志，确保UART中断能及时处理
    for(uint32_t i = 0; i < 10; i++) {
      HAL_Delay(10);
      // 检查是否有新的 UART 数据 (取消睡眠)
      if(g_wakeupFlag) {
        g_wakeupFlag = 0;
        OLED_Clear();
        OLED_ShowString(0, 0, "Sleep Cancelled!");
        OLED_Update();
        HAL_Delay(1000);
        return;  // 取消睡眠
      }
    }
  }
}

/**
  * @brief  安全地进入睡眠模式 (带保护机制)
  * @retval None
  */
void EnterSleepModeSafe(void)
{
  // 检查安全模式标志
  if(g_safeModeEnabled) {
    return;  // 安全模式下不进入睡眠
  }
  
  // 检查调试器
  if(CheckDebuggerAttached()) {
    g_safeModeEnabled = 1;
    g_systemMode = MODE_SAFE_DEBUG;
    OLED_Clear();
    OLED_ShowString(0, 0, "Debugger detected!");
    OLED_ShowString(0, 16, "Sleep disabled");
    OLED_Update();
    HAL_Delay(2000);
    return;
  }
  
  // 安全延时，给用户时间打断
  SafeModeDelay(SAFE_MODE_DELAY_MS);
  
  // 再次检查
  if(g_safeModeEnabled || g_systemMode != MODE_ACTIVE) {
    return;
  }
  
  // 真正进入睡眠
  EnterSleepMode();
}

/**
  * @brief  进入睡眠模式 (SLEEP模式)
  * @retval None
  */
void EnterSleepMode(void)
{
  // 关闭不需要的外设以节省功耗
  HAL_TIM_Base_Stop_IT(&htim2);  // 停止定时器中断
  
  // 关闭 OLED 显示
  OLED_Clear();
  OLED_ShowString(0, 0, "Sleep Mode");
  OLED_Update();
  
  // 关闭 LED
  HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_RESET);
  
  // 设置系统状态为睡眠
  g_systemMode = MODE_SLEEP;
  g_activeTimeout = 0;
  dataCollectionDone = 0;
  
  // 清除温湿度数据有效性
  dht11_data_valid = 0;
  
  // 确保 UART 接收中断已启用 (用于唤醒)
  HAL_UART_Receive_IT(&huart3, &uart_rx_buffer[0], 1);
  
  // 确保 USART3 中断在 NVIC 中启用
  HAL_NVIC_EnableIRQ(USART3_IRQn);
  
  // 确保 EXTI2 中断在 NVIC 中启用 (PA2 GPIO唤醒)
  HAL_NVIC_EnableIRQ(EXTI2_IRQn);
  
  // 清除可能存在的挂起中断标志
  __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_2);
  
  // 添加短暂延时确保OLED显示完成
  HAL_Delay(100);
}

/**
  * @brief  退出睡眠模式，进入激活状态
  * @retval None
  */
void ExitSleepMode(void)
{
  // 复位I2C1外设（清除可能的挂起状态）
  __HAL_RCC_I2C1_FORCE_RESET();
  HAL_Delay(5);
  __HAL_RCC_I2C1_RELEASE_RESET();
  HAL_Delay(5);
  
  // 重新初始化I2C外设（STOP模式会关闭外设时钟）
  MX_I2C1_Init();
  
  // 重新初始化串口（确保通信正常）
  MX_USART3_UART_Init();
  
  // 重新启动 UART 接收中断
  HAL_UART_Receive_IT(&huart3, &uart_rx_buffer[0], 1);
  
  // 重新初始化OLED
  OLED_Init();
  
  // 重新初始化定时器
  HAL_TIM_Base_Start_IT(&htim2);
  
  // 重新添加任务到调度器
  SCH_Init();
  SCH_AddTask(Task_ADC_Read, 100);
  SCH_AddTask(Task_DHT11_Read, 2000);
  SCH_AddTask(Task_OLED_Update, 200);
  SCH_AddTask(Task_LED_Control, 100);
  SCH_AddTask(Task_ESP32_Send, 5000);
  
  // 设置系统状态为激活
  g_systemMode = MODE_ACTIVE;
  g_activeTimeout = 0;
  dataCollectionDone = 0;
  
  // 显示激活状态
  OLED_Clear();
  OLED_ShowString(0, 0, "Active Mode");
  OLED_Update();
  
  // LED 闪烁表示唤醒
  HAL_GPIO_TogglePin(LED1_GPIO_Port, LED1_Pin);
  
  // 发送唤醒成功响应给ESP32
  uint8_t ack[] = "WAKEUP_OK\r\n";
  HAL_UART_Transmit(&huart3, ack, sizeof(ack)-1, 100);
}

/**
  * @brief  处理 UART 接收到的命令
  * @param  cmd: 命令字节
  * @retval None
  */
void ProcessUartCommand(uint8_t cmd)
{
  switch(cmd) {
    case CMD_WAKEUP:
      // 唤醒命令 - 任何状态下都响应
      // 立即发送响应，不管当前状态
      {
        uint8_t ack[] = "WAKEUP_OK\r\n";
        HAL_UART_Transmit(&huart3, ack, sizeof(ack)-1, 100);
      }
      // 如果在睡眠模式，设置唤醒标志
      if(g_systemMode == MODE_SLEEP) {
        g_wakeupFlag = 1;
      }
      break;
      
    case CMD_SLEEP:
      // 进入睡眠命令
      if(g_systemMode == MODE_ACTIVE) {
        uint8_t ack[] = "SLEEP_OK\r\n";
        HAL_UART_Transmit(&huart3, ack, sizeof(ack)-1, 100);
        HAL_Delay(10);  // 确保发送完成
        EnterSleepModeSafe();  // 使用安全版本
      }
      break;
      
    case CMD_GET_DATA:
      // 立即采集并发送数据
      if(g_systemMode == MODE_ACTIVE) {
        CollectAndSendData();
      } else {
        // 如果在睡眠模式，先唤醒
        g_wakeupFlag = 1;
      }
      break;
      
    default:
      // 未知命令，发送错误响应
      if(g_systemMode == MODE_ACTIVE) {
        uint8_t err[] = "UNKNOWN_CMD\r\n";
        HAL_UART_Transmit(&huart3, err, sizeof(err)-1, 100);
      }
      break;
  }
}

/**
  * @brief  立即采集数据并发送
  * @retval None
  */
void CollectAndSendData(void)
{
  // 立即读取 ADC
  HAL_ADC_Start(&hadc1);
  HAL_ADC_PollForConversion(&hadc1, 100);
  adc_value_pa1 = HAL_ADC_GetValue(&hadc1);
  HAL_ADC_Stop(&hadc1);
  
  // 触发 DHT11 读取
  DHT11_StartRead();
  
  // 等待 DHT11 数据就绪 (最多等待 3 秒)
  uint32_t timeout = 3000;
  while(!DHT11_IsDataReady() && timeout > 0) {
    DHT11_Process();
    HAL_Delay(10);
    timeout -= 10;
  }
  
  if(DHT11_IsDataReady()) {
    DHT11_GetData(&dht11_data);
    dht11_data_valid = 1;
  }
  
  // 立即发送数据
  Task_ESP32_Send();
  
  // 更新 OLED
  Task_OLED_Update();
  
  dataCollectionDone = 1;
}

/**
  * @brief  UART 接收完成回调函数
  * @param  huart: UART 句柄
  * @retval None
  */
// UART接收缓冲区
volatile uint8_t g_uartRxBuffer = 0;
volatile uint8_t g_uartRxReady = 0;

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if(huart->Instance == USART3) {
    // 在中断中只保存数据，不处理，避免在中断中执行耗时操作
    g_uartRxBuffer = uart_rx_buffer[0];
    g_uartRxReady = 1;
    
    // 重新启动接收中断
    HAL_UART_Receive_IT(&huart3, &uart_rx_buffer[0], 1);
  }
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
