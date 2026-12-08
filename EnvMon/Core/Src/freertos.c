/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include"OLED.h"
#include<stdio.h>
#include"adc.h"
#include"dht11.h"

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
/* USER CODE BEGIN Variables */

uint16_t adc_buf[4];   /* DMA搬运的目标：4个通道的原始读数 */


/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
	OLED_Init();                              /* ��ʼ��OLED���˿�I2C1����main()��ʼ���ã� */
	DWT_Init();     /* 启动DWT计时器，DHT11_Read依赖它 */
	OLED_Clear();                             /* ������ȫ�� */
  HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_buf, 4);  /* 新增：启动ADC+DMA，之后数据自动进数组 */

	OLED_ShowString(8, 24, "EnvMon Station", OLED_8X16);   /* ��һ���֣�����(8,24) */
	OLED_ShowString(40, 40, "Hello!", OLED_8X16);          /* �ڶ����֣�����(40,40) */
	OLED_Update();                             /* �ѻ��õ����ݷ��͵���Ļ */

	for(;;)
	{    printf("Rain:%4u  Soil:%4u  Light:%4u  Temp:%4u\r\n",
           adc_buf[0], adc_buf[1], adc_buf[2], adc_buf[3]);  /* 新增 */
			HAL_GPIO_WritePin(GPIOA, LED_G_Pin, GPIO_PIN_RESET);
			osDelay(500);
			HAL_GPIO_WritePin(GPIOA, LED_G_Pin, GPIO_PIN_SET);
			osDelay(500);
			uint8_t humi = 0, temp = 0;
	if (DHT11_Read(&humi, &temp) == 0) {
			printf("Humi:%d%%RH  Temp:%dC\r\n", humi, temp);
	} else {
			printf("DHT11 read fail\r\n");
	}

	}

  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

