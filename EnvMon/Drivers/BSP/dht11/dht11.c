#include "dht11.h"

/* ===== 微秒级延时（DWT 计数器）===== */
void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;  /* 打开调试跟踪单元 */
    DWT->CYCCNT = 0;                                  /* 计数器清零 */
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;              /* 启动计数 */
}

void DWT_Delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks  = us * 72;   /* 72MHz：每周期=1/72us，数够72*us个周期 */
    while ((DWT->CYCCNT - start) < ticks);
}


/* ===== 引脚方向切换：单总线要"能说能听" ===== */
void DHT11_Mode_Output(void)   /* 输出模式：主机说话用 */
{
    GPIO_InitTypeDef gi = {0};
    gi.Pin = DHT11_PIN;
    gi.Mode = GPIO_MODE_OUTPUT_PP;      /* 推挽输出 */
    gi.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_PORT, &gi);
}

void DHT11_Mode_Input(void)    /* 输入模式：听 DHT11 应答/数据用 */
{
    GPIO_InitTypeDef gi = {0};
    gi.Pin = DHT11_PIN;
    gi.Mode = GPIO_MODE_INPUT;
    gi.Pull = GPIO_NOPULL;              /* 上拉靠模块板载电阻 */
    HAL_GPIO_Init(DHT11_PORT, &gi);
}

/* ===== 起始信号 + 应答检测：返回0=应答成功 ===== */
uint8_t DHT11_Start(void)
{
    /* ① 主机拉低喊话：手册要求 ≥18ms，我们拉 20ms */
    DHT11_Mode_Output();
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_RESET);
    DWT_Delay_us(20000);              /* 20ms = 20000us，DWT 也扛得住 */

    /* ② 释放总线 30us，然后切输入交出总线控制权 */
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    DWT_Delay_us(30);
    DHT11_Mode_Input();

    /* ③ 等 DHT11 应答：它先拉低 80us，再拉高 80us */
    uint8_t retry = 100;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
        if (--retry == 0) return 1;   /* 100us 还没人拉低=没应答 */
        DWT_Delay_us(1);
    }
    retry = 100;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET) {
        if (--retry == 0) return 1;   /* 低电平太长=总线异常 */
        DWT_Delay_us(1);
    }
    return 0;                          /* 两个 80us 都等到了，应答正常 */
}

/* ===== 等引脚出现指定电平，100us 超时保护 ===== */
static uint8_t wait_level(GPIO_PinState state)
{
    uint32_t t = DWT->CYCCNT;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) != state) {
        if ((DWT->CYCCNT - t) > (uint32_t)100 * 72)  /* 超过100us没等到 */
            return 1;                                  /* 失败 */
    }
    return 0;
}

/* ===== 读一位：低电平前奏后，量高电平宽窄 ===== */
static uint8_t read_bit(void)
{
    uint32_t t;
    if (wait_level(GPIO_PIN_RESET)) return 0xFF;   /* ① 等低电平 */
    if (wait_level(GPIO_PIN_SET))   return 0xFF;   /* ② 等高电平开始 */
    t = DWT->CYCCNT;                                /*    掐表！ */
    if (wait_level(GPIO_PIN_RESET)) return 0xFF;   /* ③ 等高电平结束 */
    return ((DWT->CYCCNT - t) > (uint32_t)40 * 72) ? 1 : 0;  /* 宽=1 窄=0 */
}

/* ===== 总入口：一次完整读取 ===== */
uint8_t DHT11_Read(uint8_t *humi, uint8_t *temp)
{
    uint8_t data[5] = {0};

    if (DHT11_Start()) return 1;          /* 敲门失败 */

    for (uint8_t i = 0; i < 40; i++) {
        uint8_t b = read_bit();
        if (b == 0xFF) return 1;          /* 某位超时=通信断了 */
        data[i / 8] <<= 1;                /* 腾出最低位 */
        data[i / 8] |= b;                 /* 新位放进最低位 */
    }

    /* 校验和：前4字节之和的低8位 == 第5字节 */
    if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4])
        return 1;

    *humi = data[0];                      /* 湿度整数 */
    *temp = data[2];                      /* 温度整数 */
    return 0;
}
