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
#include <stdio.h>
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

/* USER CODE BEGIN PV */
volatile uint8_t work_mode = 0;   // 0 = AUTO, 1 = MANUAL
uint16_t adc_val = 0;    // 原始 ADC �? (0~4095)
uint8_t temp_index = 0;  // 温度指数 (0~100)
char oled_buf[24];       // 拼装文字用的缓存
volatile uint8_t fan_speed = 0; // 当前目标风�?? (0~100)
volatile uint8_t temp_limit=50;
volatile uint8_t manual_speed=0;
uint8_t temp_alarm = 55;
uint8_t alarm_flag = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM2_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define OLED_ADDR 0x78

void OLED_WriteCmd(uint8_t cmd)
{
    HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR, 0x00, I2C_MEMADD_SIZE_8BIT, &cmd, 1, 100);
}

void OLED_WriteData(uint8_t data)
{
    HAL_I2C_Mem_Write(&hi2c1, OLED_ADDR, 0x40, I2C_MEMADD_SIZE_8BIT, &data, 1, 100);
}

void OLED_SetPos(uint8_t page, uint8_t x)
{
    OLED_WriteCmd(0xB0 + page);
    OLED_WriteCmd(0x00 + (x & 0x0F));
    OLED_WriteCmd(0x10 + ((x >> 4) & 0x0F));
}

void OLED_Clear(void)
{
    for (uint8_t p = 0; p < 8; p++)
    {
        OLED_SetPos(p, 0);
        for (uint8_t x = 0; x < 128; x++)
        {
            OLED_WriteData(0x00);
        }
    }
}

void OLED_Init(void)
{
    HAL_Delay(100);
    OLED_WriteCmd(0xAE); // 关显�?
    OLED_WriteCmd(0x20); // 寻址模式
    OLED_WriteCmd(0x02); // 页寻�?模式
    OLED_WriteCmd(0xA1); // 左右正常显示
    OLED_WriteCmd(0xC8); // 上下正常显示
    OLED_WriteCmd(0x8D); // 电荷泵设�?
    OLED_WriteCmd(0x14); // �?启电荷泵
    OLED_WriteCmd(0xAF); // �?显示
    OLED_Clear();
}

// 精简 5x7 点阵字库（仅包含本项目用到的字符�?
const uint8_t* OLED_GetGlyph(char c)
{
    static const uint8_t g_space[5] = {0x00, 0x00, 0x00, 0x00, 0x00};
    static const uint8_t g_colon[5] = {0x00, 0x00, 0x14, 0x00, 0x00};
    static const uint8_t g_num[10][5] = {
        {0x3E, 0x41, 0x41, 0x41, 0x3E}, // 0
        {0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
        {0x62, 0x51, 0x49, 0x45, 0x42}, // 2
        {0x22, 0x41, 0x49, 0x49, 0x36}, // 3
        {0x0F, 0x08, 0x08, 0x7F, 0x08}, // 4
        {0x27, 0x45, 0x45, 0x45, 0x39}, // 5
        {0x3E, 0x49, 0x49, 0x49, 0x30}, // 6
        {0x01, 0x61, 0x19, 0x05, 0x03}, // 7
        {0x36, 0x49, 0x49, 0x49, 0x36}, // 8
        {0x06, 0x49, 0x49, 0x49, 0x3E}  // 9
    };
    static const uint8_t g_A[5] = {0x7E, 0x09, 0x09, 0x09, 0x7E};
    static const uint8_t g_C[5] = {0x3E, 0x41, 0x41, 0x41, 0x22};
    static const uint8_t g_D[5] = {0x7F, 0x41, 0x41, 0x41, 0x3E};
    static const uint8_t g_E[5] = {0x7F, 0x49, 0x49, 0x49, 0x41};
    static const uint8_t g_F[5] = {0x7F, 0x09, 0x09, 0x09, 0x01};
    static const uint8_t g_I[5] = {0x00, 0x41, 0x7F, 0x41, 0x00};
    static const uint8_t g_L[5] = {0x7F, 0x40, 0x40, 0x40, 0x40};
    static const uint8_t g_M[5] = {0x7F, 0x02, 0x04, 0x02, 0x7F};
    static const uint8_t g_N[5] = {0x7F, 0x04, 0x08, 0x10, 0x7F};
    static const uint8_t g_O[5] = {0x3E, 0x41, 0x41, 0x41, 0x3E};
    static const uint8_t g_P[5] = {0x7F, 0x09, 0x09, 0x09, 0x06};
    static const uint8_t g_R[5] = {0x7F, 0x09, 0x19, 0x29, 0x46};
    static const uint8_t g_S[5] = {0x26, 0x49, 0x49, 0x49, 0x32};
    static const uint8_t g_T[5] = {0x01, 0x01, 0x7F, 0x01, 0x01};
    static const uint8_t g_U[5] = {0x3F, 0x40, 0x40, 0x40, 0x3F};
    static const uint8_t g_V[5] = {0x1F, 0x20, 0x40, 0x20, 0x1F};

    if (c >= '0' && c <= '9') return g_num[c - '0'];
    switch (c)
    {
        case ':': return g_colon;
        case 'A': return g_A; case 'C': return g_C; case 'D': return g_D;
        case 'E': return g_E; case 'F': return g_F; case 'I': return g_I; case 'L': return g_L;
        case 'M': return g_M; case 'N': return g_N; case 'O': return g_O;
        case 'P': return g_P; case 'R': return g_R; case 'S': return g_S;
        case 'T': return g_T; case 'U': return g_U; case 'V': return g_V;
        default:  return g_space;
    }
}

// 在指定行(0~7)和列(0~20)显示字符串（请用大写字母和数字）
void OLED_Print(uint8_t line, uint8_t col, const char *str)
{
    OLED_SetPos(line, col * 6);
    while (*str)
    {
        const uint8_t *glyph = OLED_GetGlyph(*str++);
        for (uint8_t i = 0; i < 5; i++) OLED_WriteData(glyph[i]);
        OLED_WriteData(0x00); // 字符间距
    }
}

// 读取热敏电阻 ADC �?
uint16_t Read_Temp_ADC(void)
{
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 16; i++)
    {
        HAL_ADC_Start(&hadc1);
        HAL_ADC_PollForConversion(&hadc1, 50);
        sum += HAL_ADC_GetValue(&hadc1);
        HAL_ADC_Stop(&hadc1);
    }
    return (uint16_t)(sum / 16);
}
void Motor_SetSpeed(uint8_t speed){
		if(speed==0){
		HAL_GPIO_WritePin (GPIOB,GPIO_PIN_12,GPIO_PIN_RESET );
		HAL_GPIO_WritePin (GPIOB,GPIO_PIN_13,GPIO_PIN_RESET );
		__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_3,0);
		}
		else{
		HAL_GPIO_WritePin (GPIOB,GPIO_PIN_12,GPIO_PIN_SET );
		HAL_GPIO_WritePin (GPIOB,GPIO_PIN_13,GPIO_PIN_RESET );
		__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_3,speed*10);
		}
	}
void RGB_set(uint8_t R,uint8_t G,uint8_t B){
		if(R==1){
		HAL_GPIO_WritePin(GPIOB,GPIO_PIN_15,GPIO_PIN_RESET);
	}else{
		HAL_GPIO_WritePin(GPIOB,GPIO_PIN_15,GPIO_PIN_SET);
	}
		if(G==1){
		HAL_GPIO_WritePin(GPIOA,GPIO_PIN_8,GPIO_PIN_RESET);
	}else{
		HAL_GPIO_WritePin(GPIOA,GPIO_PIN_8,GPIO_PIN_SET);
	}
		if(B==1){
		HAL_GPIO_WritePin(GPIOA,GPIO_PIN_11,GPIO_PIN_RESET);
	}else{
		HAL_GPIO_WritePin(GPIOA,GPIO_PIN_11,GPIO_PIN_SET);
	}
}
void buzzer_Set(uint8_t on){
	if(on==1){
		HAL_GPIO_WritePin(GPIOB,GPIO_PIN_14,GPIO_PIN_RESET);
	}else{
		HAL_GPIO_WritePin(GPIOB,GPIO_PIN_14,GPIO_PIN_SET);
	}
}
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

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_3);
  Motor_SetSpeed(0);
HAL_ADCEx_Calibration_Start(&hadc1); // ADC 上电校准
  OLED_Init();                         // 初始化并清屏
  OLED_Print(0, 0, "SMART FAN V2");    // �?0行固定显示标�?
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
		// 1. 按键�?测（PB1 按下切换模式�?
    if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_RESET)
    {
        HAL_Delay(20); // 消抖
        if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_RESET)
        {
            work_mode = !work_mode;
            while (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_RESET); // 等待松手
        }
    }

    // 2. 读取热敏电阻
    static uint32_t smooth_adc = 0;
    uint16_t raw_adc = Read_Temp_ADC();
    if (smooth_adc == 0)
    {
        smooth_adc = raw_adc;
    }
    else
    {
        smooth_adc = (smooth_adc * 7 + raw_adc) / 8;
    }
    adc_val = (uint16_t)smooth_adc;
    temp_index = (uint8_t)((4095 - adc_val) * 100 / 4095);

    if (work_mode == 1)
    {
        fan_speed = manual_speed;
    }
    else
    {
        if (temp_index < temp_limit)
        {
            fan_speed = 0;
        }
        else
        {
            uint16_t calc_speed = (uint16_t)(temp_index - temp_limit) * 5 + 30;
            if (calc_speed > 100)
            {
                fan_speed = 100;
            }
            else
            {
                fan_speed = (uint8_t)calc_speed;
            }
        }
    }

	Motor_SetSpeed(fan_speed);

    if (temp_index >= temp_alarm)
    {
        alarm_flag = 1;
    }
    else
    {
        alarm_flag = 0;
    }

    if (alarm_flag == 1)
    {
        RGB_set(1, 0, 0);
        buzzer_Set(1);
    }
    else if (fan_speed == 0)
    {
        RGB_set(0, 1, 0);
        buzzer_Set(0);
    }
    else
    {
        RGB_set(0, 0, 1);
        buzzer_Set(0);
    }

    // 3. 刷新屏幕（隔�?行显示，排版更清爽）
    if (work_mode == 0)
    {
        OLED_Print(2, 0, "MODE: AUTO  ");
    }
    else
    {
        OLED_Print(2, 0, "MODE: MANUAL");
    }

     sprintf(oled_buf, "SPD : %3d ", fan_speed);
    OLED_Print(4, 0, oled_buf);

    sprintf(oled_buf, "TEMP:%3d LIM:%3d ", temp_index, temp_limit);
    OLED_Print(6, 0, oled_buf);

    HAL_Delay(100);
  
  }
  /* USER CODE END 3 */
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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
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
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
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
  hi2c1.Init.ClockSpeed = 400000;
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

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 71;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_3) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */
  HAL_TIM_MspPostInit(&htim2);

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
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12|GPIO_PIN_13, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14|GPIO_PIN_15, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8|GPIO_PIN_11, GPIO_PIN_SET);

  /*Configure GPIO pin : PA1 */
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PA3 */
  GPIO_InitStruct.Pin = GPIO_PIN_3;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PB1 */
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : PB12 PB13 PB14 PB15 */
  GPIO_InitStruct.Pin = GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : PA8 PA11 */
  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_11;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI3_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(EXTI3_IRQn);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){
	if(GPIO_Pin==GPIO_PIN_3){
		static uint32_t last_tick = 0;
		uint32_t now = HAL_GetTick();
		if (now - last_tick < 15) return;
		// 1. 极短空循环等大约 0.2 毫秒（加 volatile 防止编译器嫌它啥也没干把它优化删掉）
		for (volatile uint16_t i = 0; i < 2000; i++);
		// 2. 回头再查�?�? PA3：如果已经弹回高电平，说明只是电机假毛刺，直接忽略！
		if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_3) != GPIO_PIN_RESET) return;
		last_tick = now;
		if (work_mode ==1){
			if(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==GPIO_PIN_SET){
				if(manual_speed <=95)
				manual_speed+=5;
				else{
				manual_speed =100;
				}	
			}else{
				if(manual_speed >=5)
				manual_speed-=5;
				else{
				manual_speed =0;
			
			}
		}
	}else{
		if(HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_1)==GPIO_PIN_SET){
					if(temp_limit<=99)
					temp_limit+=1;
					else{
					temp_limit =100;
					}	
				}else{
					if(temp_limit >=1)
					temp_limit-=1;
					else{
					temp_limit =0;
	}
  }

 }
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

#ifdef  USE_FULL_ASSERT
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
