# EnvMon-Station 环境监测站

基于 STM32F103C8T6 + FreeRTOS 的多任务环境监测系统：
实时采集雨量、土壤湿度、光照、热敏温度、空气温湿度（DHT11），
OLED 本地显示 + 串口输出 + 雨量超阈蜂鸣器报警。

## 功能
- 4 路 ADC 模拟采集（雨量/土壤/光敏/NTC 热敏，PA4~PA7，DMA 循环搬运）
- DHT11 单总线温湿度（PB5，DWT 微秒延时软件时序）
- 0.96" OLED 硬件 I2C 显示（PB6/PB7，SSD1306）
- 雨量超阈报警（PB0 有源蜂鸣器，防抖 3 次确认）
- 系统自检：运行秒数 / 队列丢包 / DHT 失败计数上屏

## 任务架构（FreeRTOS / CMSIS-RTOS2）
| 任务 | 职责 | 节奏 |
|---|---|---|
| SensorTask | ADC 快照 + DHT11 采集 → 打包 EnvData 发双队列 | 1.2s |
| DisplayTask | 收队列刷 OLED | 事件驱动 |
| MonitorTask | 收队列 printf 串口 | 事件驱动 |
| HeartbeatTask | LED 心跳 | 500ms |

## 编译与烧录
- 环境：STM32CubeMX + Keil MDK5（AC5）
- 打开 `EnvMon/MDK-ARM/EnvMon.uvprojx`，F7 编译（0 Error 0 Warning）
- DAP-Link / ST-Link SWD 烧录，或直接用 `MDK-ARM/EnvMon/EnvMon.hex`

## 接线
| 模块 | 引脚 |
|---|---|
| OLED I2C | SCL→PB6, SDA→PB7, VCC→3.3V |
| DHT11 | DATA→PB5, VCC→3.3V |
| 雨量 SIG | PA4 |
| 土壤 AO | PA5 |
| 光敏 AO | PA6 |
| NTC AO | PA7（模块 VCC 一律 3.3V） |
| 蜂鸣器 I/O | PB0 |

## 目录结构
EnvMon/
├── Core/            # CubeMX 生成 + 用户任务代码（freertos.c）
├── Drivers/BSP/     # OLED / DHT11 板级驱动
└── MDK-ARM/         # Keil 工程

## License
项目代码 MIT；OLED 驱动基于 zeruns 移植版（LGPL-3.0），保留原协议声明。
