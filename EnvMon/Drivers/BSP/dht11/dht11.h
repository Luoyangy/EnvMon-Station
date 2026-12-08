#ifndef __DHT11_H
#define __DHT11_H

#include "main.h"

/* DHT11 数据引脚（PB5）——宏集中放头文件，以后挪脚只改这里 */
#define DHT11_PORT  GPIOB
#define DHT11_PIN   GPIO_PIN_5

uint8_t DHT11_Read(uint8_t *humi, uint8_t *temp);  /* 返回0成功 1失败 */
void DWT_Init(void);   /* 启动微秒计时表，上电调一次 */

#endif
