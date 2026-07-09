/**
 ******************************************************************************
 * @file    bsp_dht11.c
 * @brief   DHT11 数字温湿度传感器 —— 单总线协议驱动
 *
 * ## DHT11 通信协议时序
 *  ┌────────────────────────────────────────────────────────────┐
 *  │  MCU 起始信号  │  DHT11 应答   │  40 位数据（5 字节）      │
 *  │────────────────│───────────────│───────────────────────────│
 *  │ >18ms 低电平   │ ~80µs 低电平  │ 位格式:                   │
 *  │ 20–40µs 高电平 │ ~80µs 高电平  │   "0": 50µs 低 + 26µs 高 │
 *  │                │               │   "1": 50µs 低 + 70µs 高 │
 *  └────────────────────────────────────────────────────────────┘
 *
 * ## 数据格式（5 字节）
 *  Byte 0 : 湿度整数部分    （20 –  90 %RH）
 *  Byte 1 : 湿度小数部分    （DHT11 始终为 0）
 *  Byte 2 : 温度整数部分    （ 0 –  50 °C）
 *  Byte 3 : 温度小数部分    （DHT11 始终为 0）
 *  Byte 4 : 校验和 = Byte0 + Byte1 + Byte2 + Byte3 的低 8 位
 *
 * ## 注意事项
 *  - 所有微秒级延时依赖 bsp_delay 模块（DWT 周期计数器）。
 *  - 在约 4–5 ms 的数据传输窗口内关闭全局中断，防止 ISR 抖动
 *    影响脉宽测量精度。
 *  - DHT11 采样率 ≤ 1 Hz，两次读取之间请至少间隔 1 秒。
 ******************************************************************************
 */

/* 头文件 --------------------------------------------------------------------*/
#include "bsp_dht11.h"
#include "main.h"        /* DHT11_DATA_Pin / DHT11_DATA_GPIO_Port 引脚定义 */
#include "bsp_delay.h"   /* Delay_us() 微秒延时 */
#include "stm32f1xx_hal.h"

/* 私有宏定义 ----------------------------------------------------------------*/

/**
 * @brief  直接读取 DHT11 DATA 引脚电平。
 *         返回非零值（真）表示引脚为高电平。
 * @note   在微秒级时序关键循环中直接访问 IDR 寄存器，
 *         避免 HAL_GPIO_ReadPin() 的函数调用开销。
 */
#define DHT11_DQ_READ()   ((DHT11_DATA_GPIO_Port->IDR & DHT11_DATA_Pin) != 0U)

/** @brief  拉低 DATA 引脚（输出模式，写 BSRR 复位寄存器） */
#define DHT11_DQ_LOW()    (DHT11_DATA_GPIO_Port->BRR  = DHT11_DATA_Pin)

/** @brief  拉高 DATA 引脚（输出模式，写 BSRR 置位寄存器） */
#define DHT11_DQ_HIGH()   (DHT11_DATA_GPIO_Port->BSRR = DHT11_DATA_Pin)

/* 私有常量 — DHT11 时序参数（单位：微秒）------------------------------------*/

#define DHT11_START_LOW_US   20000U   /* MCU 起始信号:  拉低  > 18 ms      */
#define DHT11_START_HIGH_US    30U   /* MCU 释放总线:  保持 20–40 µs     */
#define DHT11_RESP_TIMEOUT_US 120U   /* 等待 DHT11 应答边沿的超时时间    */
#define DHT11_BIT_SAMPLE_US    40U   /* 位采样点（上升沿之后延时取样）:
                                         0-bit 高电平 ≈ 26 µs
                                         1-bit 高电平 ≈ 70 µs
                                         延时 40 µs 可可靠区分二者       */
#define DHT11_BIT_TIMEOUT_US  100U   /* 等待单个位边沿的超时时间          */

/* -------------------------------------------------------------------------- */
/*                       静态辅助函数 —— 引脚模式切换                         */
/* -------------------------------------------------------------------------- */

/**
 * @brief  将 DHT11 DATA 引脚配置为输出模式（开漏 + 上拉）。
 * @note   发送起始信号前调用。
 */
static void DHT11_PinMode_Output(void)
{
    GPIO_InitTypeDef cfg = {0};
    cfg.Pin   = DHT11_DATA_Pin;
    cfg.Mode  = GPIO_MODE_OUTPUT_OD;   /* 开漏输出，适合单总线共享 */
    cfg.Pull  = GPIO_PULLUP;
    cfg.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(DHT11_DATA_GPIO_Port, &cfg);
}

/**
 * @brief  将 DHT11 DATA 引脚配置为输入模式（带上拉）。
 * @note   读取传感器应答与数据位之前调用。
 *         外部上拉电阻（4.7–10 kΩ）在空闲时保持总线为高电平。
 */
static void DHT11_PinMode_Input(void)
{
    GPIO_InitTypeDef cfg = {0};
    cfg.Pin   = DHT11_DATA_Pin;
    cfg.Mode  = GPIO_MODE_INPUT;
    cfg.Pull  = GPIO_PULLUP;
    HAL_GPIO_Init(DHT11_DATA_GPIO_Port, &cfg);
}

/* -------------------------------------------------------------------------- */
/*                          对外接口实现                                      */
/* -------------------------------------------------------------------------- */

/**
 * @brief  初始化 DHT11 —— 配置 DATA 引脚并校准延时引擎。
 * @note   开发板初始化阶段调用一次，放在 SystemClock_Config() 之后。
 */
void DHT11_Init(void)
{
    Delay_Init();                /* 使能 DWT 周期计数器，供微秒延时使用 */
    DHT11_PinMode_Output();      /* 默认状态：上拉保持总线高电平        */
    DHT11_DQ_HIGH();             /* 确保总线起始状态确定               */
}

/**
 * @brief  从 DHT11 阻塞读取温湿度（约 25 ms）。
 * @param  humidity    : [出] 相对湿度，0–100 %RH
 * @param  temperature : [出] 温度，0–50 °C
 * @retval DHT11_OK / DHT11_ERR_TIMEOUT / DHT11_ERR_CRC
 */
uint8_t DHT11_ReadData(uint8_t *humidity, uint8_t *temperature)
{
    /* --- 参数合法性检查 --- */
    if ((humidity == NULL) || (temperature == NULL)) {
        return DHT11_ERR_TIMEOUT;
    }

    uint8_t buf[5] = {0};   /* 存放 DHT11 返回的 5 字节原始数据        */
    uint8_t i, bit_idx;

    /* ================================================================== */
    /*  步骤 1 : 发送起始信号（MCU → DHT11）                               */
    /* ================================================================== */

    DHT11_PinMode_Output();

    DHT11_DQ_LOW();                      /* 拉低总线 > 18 ms             */
    Delay_ms(20);

    DHT11_DQ_HIGH();                     /* 释放总线 20–40 µs            */
    Delay_us(DHT11_START_HIGH_US);

    /* ================================================================== */
    /*  步骤 2 : 切换为输入模式，等待 DHT11 应答                            */
    /*           以下为时序关键区 —— 关闭全局中断                           */
    /* ================================================================== */

    DHT11_PinMode_Input();
    __disable_irq();

    /* 2a. DHT11 应在 ~120 µs 内拉低总线（应答前导） */
    uint32_t timeout = 0U;
    while (DHT11_DQ_READ()) {
        if (++timeout > DHT11_RESP_TIMEOUT_US) {
            __enable_irq();
            return DHT11_ERR_TIMEOUT;
        }
        Delay_us(1);
    }

    /* 2b. DHT11 拉低约 80 µs 后释放为高电平约 80 µs。
     *     等待总线变为高电平。 */
    timeout = 0U;
    while (!DHT11_DQ_READ()) {
        if (++timeout > DHT11_RESP_TIMEOUT_US) {
            __enable_irq();
            return DHT11_ERR_TIMEOUT;
        }
        Delay_us(1);
    }

    /* 2c. 等待 DHT11 再次拉低总线（第一个数据位的起始） */
    timeout = 0U;
    while (DHT11_DQ_READ()) {
        if (++timeout > DHT11_RESP_TIMEOUT_US) {
            __enable_irq();
            return DHT11_ERR_TIMEOUT;
        }
        Delay_us(1);
    }

    /* ================================================================== */
    /*  步骤 3 : 读取 40 位数据（5 字节），每字节高位在前                   */
    /* ================================================================== */

    for (i = 0U; i < 5U; i++) {
        for (bit_idx = 0U; bit_idx < 8U; bit_idx++) {
            /* 等待低→高跳变（数据位开始） */
            timeout = 0U;
            while (!DHT11_DQ_READ()) {
                if (++timeout > DHT11_BIT_TIMEOUT_US) {
                    __enable_irq();
                    return DHT11_ERR_TIMEOUT;
                }
                Delay_us(1);
            }

            /* 延时 ~40 µs 后采样:
             *   仍为高电平 → 位 '1'（70 µs 脉宽）
             *   已变低电平 → 位 '0'（26 µs 脉宽） */
            Delay_us(DHT11_BIT_SAMPLE_US);

            buf[i] <<= 1U;
            if (DHT11_DQ_READ()) {
                buf[i] |= 0x01U;          /* 该位为 1 */
            }

            /* 等待高→低跳变（当前位脉冲结束）。
             * 这样确保与下一位的低→高边沿保持同步。 */
            timeout = 0U;
            while (DHT11_DQ_READ()) {
                if (++timeout > DHT11_BIT_TIMEOUT_US) {
                    __enable_irq();
                    return DHT11_ERR_TIMEOUT;
                }
                Delay_us(1);
            }
        }
    }

    __enable_irq();

    /* ================================================================== */
    /*  步骤 4 : 校验和验证                                                */
    /* ================================================================== */

    const uint8_t checksum = (uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]);
    if (checksum != buf[4]) {
        return DHT11_ERR_CRC;
    }

    /* ================================================================== */
    /*  步骤 5 : 提取并返回温湿度结果                                       */
    /* ================================================================== */

    *humidity    = buf[0];   /* 湿度整数    */
    *temperature = buf[2];   /* 温度整数    */

    /* DHT11 的小数字节始终为 0，忽略 buf[1] / buf[3] */

    return DHT11_OK;
}

/**
 * @brief  便捷封装 —— 以 DHT11_Data 结构体形式读取。
 * @param  data : [出] 指向 DHT11_Data 结构体的指针
 * @retval 同 DHT11_ReadData()
 */
uint8_t DHT11_Read(DHT11_Data *data)
{
    if (data == NULL) {
        return DHT11_ERR_TIMEOUT;
    }
    return DHT11_ReadData(&data->humidity, &data->temperature);
}
