# EnvMon-Station 环境监测站

基于 **STM32F103C8T6 + FreeRTOS（CMSIS-RTOS2）** 的多任务环境监测系统。

实时采集雨量、土壤湿度、光照强度、热敏温度、空气温湿度五路环境数据，
OLED 本地显示 + 串口持续输出，雨量超阈值时蜂鸣器自动报警（带防抖）。

## 功能特性

- **4 路模拟采集**：ADC1 + DMA 循环模式自动搬运（雨量 / 土壤 / 光敏 / NTC 热敏，PA4~PA7）
- **数字温湿度**：DHT11 单总线时序驱动（PB5，DWT 微秒延时，校验和校验）
- **OLED 显示**：0.96" SSD1306 硬件 I2C1（PB6/PB7 @ 400kHz）
- **超阈报警**：雨量原始值连续 3 次超阈值才触发蜂鸣器（PB0），防误报
- **系统自检**：运行秒数 / 队列丢包数 / DHT 失败次数三项健康计数上屏
- **数据标定**：土壤 / 光敏两点标定换算百分比；NTC 查表法 + 线性插值输出 0.1°C 精度温度

## 硬件清单

| 器件 | 型号 / 规格 | 数量 |
|---|---|---|
| 主控板 | STM32F103C8T6（72MHz / 64KB Flash / 20KB RAM） | 1 |
| OLED | 0.96" SSD1306，I2C 接口 | 1 |
| 温湿度 | DHT11 | 1 |
| 雨量传感器 | 模拟输出型（SIG） | 1 |
| 土壤湿度 | 模拟输出型（AO） | 1 |
| 光敏模块 | 模拟输出型（AO） | 1 |
| 热敏模块 | MF52 NTC，B=3950 / R25=10kΩ | 1 |
| 蜂鸣器 | 有源（高电平触发，实测极性为准） | 1 |
| 调试器 | DAP-Link / ST-Link（SWD） | 1 |

## 接线

**⚠️ 所有模拟模块 VCC 一律接 3.3V**（PA4~PA7 非 5V 容忍引脚）。

| 模块 | 引脚 | 说明 |
|---|---|---|
| OLED | SCL→PB6，SDA→PB7，VCC→3.3V，GND→GND | 硬件 I2C1，地址 0x3C |
| DHT11 | DATA→PB5，VCC→3.3V，GND→GND | 单总线，模块自带上拉 |
| 雨量 SIG | PA4 | ADC1_IN4 |
| 土壤 AO | PA5 | ADC1_IN5 |
| 光敏 AO | PA6 | ADC1_IN6 |
| NTC AO | PA7 | ADC1_IN7 |
| 蜂鸣器 I/O | PB0 | GPIO 推挽输出 |
| 心跳 LED | PA2（板载绿色） | 程序控制，无需接线 |
| 调试串口 | USART1 TX→PA9，RX→PA10 | 115200-8-N-1 |
| SWD | SWDIO→PA13，SWCLK→PA14 | 烧录 / 调试 |

## 系统架构

```mermaid
flowchart TB
    subgraph 采集层
        A[ADC1 + DMA 循环搬运<br>PA4~PA7 → adc_buf]
        B[DHT11 单总线读取]
    end
    subgraph FreeRTOS 任务层
        S[SensorTask<br>1.2s 周期]
        DP[DisplayTask<br>事件驱动]
        M[MonitorTask<br>事件驱动]
        H[HeartbeatTask<br>500ms LED]
    end
    subgraph 输出层
        O[OLED 四行显示]
        U[串口 115200 数据流]
        Z[蜂鸣器报警]
    end
    A --> S
    B --> S
    S -- EnvData 拷贝 --> Q1[dispQueue 深度4]
    S -- EnvData 拷贝 --> Q2[logQueue 深度4]
    Q1 --> DP --> O
    Q2 --> M --> U
    S -. 超阈判断+防抖 .-> Z
    H --> LED[板载绿灯]
```

| 任务 | 职责 | 节奏 | 优先级 |
|---|---|---|---|
| SensorTask | ADC 快照 + DHT11 采集 → 打包 EnvData → 发双队列 | 1.2s | Normal |
| DisplayTask | 阻塞收 dispQueue → 刷 OLED | 事件驱动 | Normal |
| MonitorTask | 阻塞收 logQueue → printf | 事件驱动 | Normal |
| HeartbeatTask | LED 翻转（调度器心跳指示） | 500ms | Low |

## 软件设计要点

- **双队列解耦**：显示和打印是两个收件人，队列"取走即消失"，故 Sensor 发两份拷贝各进各的柜——生产者消费者完全解耦
- **事件驱动**：消费者用 `osWaitForever` 阻塞收件，无数据时零 CPU 占用；Sensor 的 Put 超时设 0，柜满丢包绝不拖死采集
- **两点标定**：`map_pct()` 限幅 + 先乘后除防整数截断；光敏为"越亮越小"型，用 `100 - map_pct()` 反向映射
- **NTC 查表法**：B 值公式 + 分压公式在 Excel 预计算 ADC-温度对照表（-10~60°C，每 10°C 一档），单片机只做查表 + 线性插值——难算的提前算，用空间换时间
- **防抖报警**：连续 3 个采样周期（≈3.6s）超阈才触发，单次干扰不误报
- **健壮性细节**：DHT11 上电暖机 1.5s + 采样间隔 1.2s（手册参数 + 余量）；DWT 超时全部采用无符号差值写法（计数器回绕安全）；任务创建检查堆内存（TOTAL_HEAP_SIZE = 8192）

## 编译与烧录

1. 安装 STM32CubeMX + Keil MDK5（ARM Compiler 5）
2. 打开 `EnvMon/MDK-ARM/EnvMon.uvprojx`
3. F7 编译（应 0 Error 0 Warning；中文字库依赖 `--no-multibyte-chars` 编译选项，工程已配好）
4. 接 DAP-Link / ST-Link，Keil 内下载；或直接烧录 `MDK-ARM/EnvMon/EnvMon.hex`
5. 如需在 CubeMX 里重新生成代码（Generate Code），USER CODE 区的自定义代码会自动保留

## 使用说明

**OLED 显示（四行，每 1.2s 刷新）**：

```
Soil: 45% Ligt: 78%    ← 土壤湿度% / 光照%
Rain: 1234 Tn:25.3C    ← 雨量原始值 / NTC温度
Humi:62%  T:26C        ← DHT11 空气温湿度
Up: 120s D:0 F:0       ← 运行秒数 / 丢包数 / DHT失败数
```

**串口输出（115200，每 1.2s 一行）**：

```
Rain: 123 Soil: 456 Ligt: 789 Tn:25.3C | Humi:62%RH T:26C  Up:120s
```

**报警行为**：雨量值持续超阈值约 3.6 秒后蜂鸣器响，擦干后约 3.6 秒停。

## 目录结构

```
EnvMon-Station/
├── README.md                       # 本文件
├── .gitignore                      # 编译产物排除规则（.map / build_log 等）
└── EnvMon/
    ├── Core/                       # 应用层（CubeMX 生成框架 + 用户代码）
    │   ├── Inc/
    │   │   ├── main.h              # 全局引入 + 引脚宏（Buzzer_Pin 等 User Label）
    │   │   ├── FreeRTOSConfig.h    # RTOS 内核配置（堆 8192 在这里改）
    │   │   ├── adc.h / dma.h / gpio.h / i2c.h / usart.h   # 各外设初始化声明
    │   │   └── stm32f1xx_hal_conf.h / stm32f1xx_it.h      # HAL 裁剪配置 / 中断声明
    │   └── Src/
    │       ├── main.c              # 入口：时钟 72MHz、外设初始化、printf 重定向、Boot OK
    │       ├── freertos.c          # ★ 主要用户代码：四个任务、双队列、报警、标定逻辑
    │       ├── adc.c / dma.c / gpio.c / i2c.c / usart.c   # 各外设初始化实现（CubeMX 生成）
    │       ├── stm32f1xx_it.c      # 中断入口
    │       ├── stm32f1xx_hal_timebase_tim.c  # HAL 时基 = TIM4（SysTick 让给 FreeRTOS）
    │       └── stm32f1xx_hal_msp.c / system_stm32f1xx.c   # HAL 底层挂钩 / 系统初始化
    ├── Drivers/
    │   ├── BSP/                    # 板级支持包（手写的设备驱动，自下而上分层）
    │   │   ├── oled/               # SSD1306 驱动（zeruns/江协移植版，LGPL-3.0）
    │   │   │   ├── OLED.c / OLED.h         # 显示 API（ShowString / Clear / Update）
    │   │   │   └── OLED_Data.c / OLED_Data.h  # 字库（ASCII 6x8/8x16 + 汉字字模）
    │   │   └── dht11/              # DHT11 单总线驱动（自研）
    │   │       └── dht11.c / dht11.h       # DWT 微秒延时 / 时序驱动 / 校验和
    │   ├── CMSIS/                  # ARM 内核头文件（Cortex-M3 寄存器定义）
    │   └── STM32F1xx_HAL_Driver/   # ST 官方 HAL 库（CubeMX 按需引入）
    ├── Middlewares/
    │   └── Third_Party/FreeRTOS/   # FreeRTOS 内核源码 + CMSIS-RTOS2 兼容层
    └── MDK-ARM/                    # Keil 工程
        ├── EnvMon.uvprojx          # ★ 双击这个打开工程
        ├── startup_stm32f103xb.s   # 启动文件（中断向量表，进入 main 前的汇编）
        └── EnvMon/
            └── EnvMon.hex          # 编译产物，可直接烧录
```

**找代码的导航口诀**：看任务逻辑 → `Core/Src/freertos.c`；看外设怎么初始化 → `Core/Src/` 对应的 `.c`；看驱动怎么实现 → `Drivers/BSP/`；改 RTOS 配置（堆/时间片）→ `Core/Inc/FreeRTOSConfig.h`。

## 开发历程

| 阶段 | 内容 |
|---|---|
| 阶段 0 | CubeMX 建工程、时钟树 72MHz、FreeRTOS 移植 |
| 阶段 1.1 | OLED 硬件 I2C 点屏（第三方驱动移植） |
| 阶段 1.2 | ADC 四通道 + DMA 循环采集 |
| 阶段 1.3 | DHT11 单总线时序驱动 |
| 阶段 2.1 | FreeRTOS 四任务拆分 + 双队列解耦 |
| 阶段 2.2 | 系统自检计数器 |
| 阶段 2.3 | 雨量报警（GPIO + 防抖） |
| 阶段 3.1 | 两点标定框架 |
| 阶段 3.2 | NTC 查表法测温 |

## TODO / 已知问题

- [ ] 土壤 / 光敏端点宏为占位值（0/4095），实测四点填入后标定精度才真正生效
- [ ] 报警分级（温湿度阈值 → 不同 LED 颜色 + 长短鸣策略）
- [ ] 预留 USART3（PB10/PB11）用于后续远程上报扩展

## License

本项目自身代码以 MIT 协议发布；OLED 驱动基于 zeruns 的移植版（LGPL-3.0）修改，保留原协议声明。
