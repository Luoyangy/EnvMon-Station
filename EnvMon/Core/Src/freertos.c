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

#define RAIN_ALARM_RAW  700u   /* 雨量报警阈值（原始ADC值），换成你③实测的中间值 */
#define SOIL_DRY    0u    /* 换成①实测值 */
#define SOIL_WET    4095u /* 换成①实测值 */
#define LGT_DARK    4095u
#define LGT_BRIGHT  0u

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* 一次环境数据的"包裹"：从采集任务寄往收件任务 */
typedef struct {
    uint16_t adc[4];    /* 雨量/土壤/光敏/热敏 原始读数 */
    uint8_t  humi;      /* 湿度整数 */
    uint8_t  temp;      /* 温度整数 */
    uint8_t  dht_ok;    /* DHT11读取是否成功 0成功 1失败 */
    int16_t  ntc_t10;   /* NTC温度×10（253 = 25.3°C），Sensor算好放进来 */
} EnvData;

osMessageQueueId_t dispQueue;   /* 显示任务专用队列（快递柜A） */
osMessageQueueId_t logQueue;    /* 打印任务专用队列（快递柜B） */

uint16_t adc_buf[4];   /* DMA搬运的目标：4个通道的原始读数 */
uint32_t up_s;      /* 系统运行秒数 */
uint32_t sent_cnt;  /* 已发包裹数 */
uint32_t drop_cnt;  /* 丢包数（柜满被拒） */
uint32_t dht_fail;  /* DHT11 失败次数 */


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

/* 用户任务：按功能拆分，各管各的 */
void SensorTask(void *argument);
void DisplayTask(void *argument);
void MonitorTask(void *argument);
void HeartbeatTask(void *argument);

const osThreadAttr_t sensorTask_attributes = {
  .name = "sensorTask",
  .stack_size = 256 * 4,                      /* 要调DHT11和打包，给大点 */
  .priority = (osPriority_t) osPriorityNormal,
};
const osThreadAttr_t displayTask_attributes = {
  .name = "displayTask",
  .stack_size = 256 * 4,                      /* sprintf吃栈 */
  .priority = (osPriority_t) osPriorityNormal,
};
const osThreadAttr_t monitorTask_attributes = {
  .name = "monitorTask",
  .stack_size = 256 * 4,                      /* printf吃栈 */
  .priority = (osPriority_t) osPriorityNormal,
};
const osThreadAttr_t heartbeatTask_attributes = {
  .name = "heartbeatTask",
  .stack_size = 128 * 4,                      /* 只闪灯，最小够用 */
  .priority = (osPriority_t) osPriorityLow,
};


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
	dispQueue = osMessageQueueNew(4, sizeof(EnvData), NULL);
	logQueue  = osMessageQueueNew(4, sizeof(EnvData), NULL);
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
	osThreadNew(SensorTask,     NULL, &sensorTask_attributes);
	osThreadNew(DisplayTask,    NULL, &displayTask_attributes);
	osThreadNew(MonitorTask,    NULL, &monitorTask_attributes);
	osThreadNew(HeartbeatTask,  NULL, &heartbeatTask_attributes);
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
  /* 功能已拆分到4个任务，此处留空兜底 */
  for(;;) { osDelay(1000); }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* 两点标定：原始值 → 0~100 百分比，带限幅 */
static uint8_t map_pct(uint16_t x, uint16_t lo, uint16_t hi)
{
    uint32_t pct;
    if (x <= lo) return 0;
    if (x >= hi) return 100;
    pct = (uint32_t)(x - lo) * 100u / (hi - lo);   /* 先乘100再除，防截断 */
    return (uint8_t)pct;
}

/* NTC温度查找表：B=3950, R25=10k, R_fixed=10k, NTC在接地端
   下标0~7 对应温度 -10,0,10,20,30,40,50,60°C
   ADC值随温度升高递减（NTC越热阻值越小） */
static const uint16_t ntc_adc_table[8] =
    {3495, 3157, 2738, 2278, 1825, 1419, 1081, 815};

/* ADC → 温度，返回值×10带1位小数（253 = 25.3°C），超出表范围限幅 */
static int16_t adc_to_temp(uint16_t adc)
{
    int32_t i;
    if (adc >= ntc_adc_table[0]) return -100;   /* 比-10°C还冷 → 限幅-10.0 */
    if (adc <= ntc_adc_table[7]) return 600;    /* 比60°C还热 → 限幅60.0 */
    for (i = 0; i < 7; i++)
    {
        if (adc <= ntc_adc_table[i] && adc >= ntc_adc_table[i + 1])
        {
            int32_t t10 = (-10 + i * 10) * 10;   /* 段左端温度×10 */
            int32_t span = ntc_adc_table[i] - ntc_adc_table[i + 1]; /* 本段跨度>0 */
            t10 += (int32_t)(ntc_adc_table[i] - adc) * 100 / span;  /* 先乘后除 */
            return (int16_t)t10;
        }
    }
    return 0;
}


/* 采集任务：每1s打包一次环境数据，抄送两份到显示/打印队列 */
void SensorTask(void *argument)
{
    EnvData pkg;
  	DWT_Init();
	  HAL_ADC_Start_DMA(&hadc1,(uint32_t*)adc_buf,4);
	  osDelay(1500);
     for(;;)
    {
        pkg.adc[0] = adc_buf[0];   /* 雨量 */
        pkg.adc[1] = adc_buf[1];   /* 土壤 */
        pkg.adc[2] = adc_buf[2];   /* 光敏 */
        pkg.adc[3] = adc_buf[3];   /* 热敏 */
        pkg.dht_ok = DHT11_Read(&pkg.humi, &pkg.temp);
        pkg.ntc_t10 = adc_to_temp(adc_buf[3]);   /* 热敏→温度，算好随包裹发 */
			/* 0成功 1失败 */
				if (osMessageQueuePut(dispQueue, &pkg, 0, 0) != osOK) drop_cnt++;
      	if (osMessageQueuePut(logQueue,  &pkg, 0, 0) != osOK) drop_cnt++;
			  if (pkg.dht_ok != 0) dht_fail++;
				static uint8_t rain_cnt = 0;
					if (adc_buf[0] > RAIN_ALARM_RAW) rain_cnt++;
					else rain_cnt = 0;
					if (rain_cnt >= 3)
							HAL_GPIO_WritePin(Buzzer_GPIO_Port, Buzzer_Pin, GPIO_PIN_SET);
					else
							HAL_GPIO_WritePin(Buzzer_GPIO_Port, Buzzer_Pin, GPIO_PIN_RESET);

        up_s++;
        osDelay(1200);
    }
}

/* 显示任务：阻塞等队列，来一包刷一屏 */
void DisplayTask(void *argument)
{
    EnvData pkg;
    char line[24];
	  OLED_Init();
    OLED_Clear();
    for(;;)
    {
        if (osMessageQueueGet(dispQueue, &pkg, NULL, osWaitForever) == osOK)
        {
											 /* DisplayTask 里，pkg 收到后 */
						uint8_t soil = map_pct(pkg.adc[1], SOIL_DRY, SOIL_WET);   /* adc[1]是土壤，方向台账对照 */
						uint8_t lgt  = 100-map_pct(pkg.adc[2], LGT_BRIGHT , LGT_DARK);
						sprintf(line, "Soil:%3u%% Ligt:%3u%%", soil, lgt);
            OLED_ShowString(0, 0, line, OLED_6X8);        /* 先贴第一行 */
            sprintf(line, "Rain:%4u Tn:%d.%dC", pkg.adc[0], pkg.ntc_t10 / 10, pkg.ntc_t10 % 10);
            OLED_ShowString(0, 10, line, OLED_6X8);

            if (pkg.dht_ok == 0)
                sprintf(line, "Humi:%d%%  T:%dC", pkg.humi, pkg.temp);
            else
                sprintf(line, "DHT11 FAIL");
            OLED_ShowString(0, 20, line, OLED_6X8);
							sprintf(line, "Up:%3us D:%u F:%u", up_s, drop_cnt, dht_fail);
	          OLED_ShowString(0, 30, line, OLED_6X8);   /* 原来这句不变，只是显示的字符串换了 */

            OLED_Update();
        }
    }
}

/* 打印任务：阻塞等队列，来一包打一条 */
void MonitorTask(void *argument)
{
    EnvData pkg;
    for(;;)
    {
        if (osMessageQueueGet(logQueue, &pkg, NULL, osWaitForever) == osOK)
        {
					printf("Rain:%4u Soil:%4u Light:%4u NTC:%4u | Humi:%d%%RH T:%dC %s Up:%us\r\n",
                   pkg.adc[0], pkg.adc[1], pkg.adc[2], pkg.adc[3],
                   pkg.humi, pkg.temp,
                   pkg.dht_ok ? "[DHT FAIL]" : "",up_s);
        }
    }
}

/* 心跳任务：只管闪灯，证明系统活着 */
void HeartbeatTask(void *argument)
{
    for(;;)
    {
        HAL_GPIO_TogglePin(GPIOA, LED_G_Pin);
        osDelay(500);
    }
}


/* USER CODE END Application */

