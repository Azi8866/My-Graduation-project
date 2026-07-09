/**
 ******************************************************************************
 * @file    bsp_delay.c
 * @brief   基于 DWT 周期计数器的微秒级精确延时
 * @note    DWT 是 Cortex-M3/M4/M7 内核内置的调试单元，
 *          其中的周期计数器（CYCCNT）随 CPU 主频递增，
 *          可实现亚微秒级分辨率，且不占用任何定时器外设。
 *
 * ## DWT 关键寄存器
 *  - DWT_CTRL   (0xE0001000) : bit 0 = CYCCNTENA（周期计数器使能）
 *  - DWT_CYCCNT (0xE0001004) : 32 位周期计数器
 *  - DEMCR      (0xE000EDFC) : bit 24 = TRCENA（必须先置位才能访问 DWT）
 ******************************************************************************
 */

/* 头文件 --------------------------------------------------------------------*/
#include "bsp_delay.h"
#include "stm32f1xx_hal.h"       /* SystemCoreClock, __IO, __disable_irq 等 */

/* 私有宏定义 ----------------------------------------------------------------*/

/* DWT 寄存器地址（部分旧版 CMSIS 头文件中未定义，在此手动补全） */
#define DWT_BASE          (0xE0001000UL)
#define DWT_CTRL          (*(__IO uint32_t *)(DWT_BASE + 0x00U))
#define DWT_CYCCNT        (*(__IO uint32_t *)(DWT_BASE + 0x04U))
#define DWT_CTRL_CYCCNTENA (1UL << 0)

#define DEMCR             (*(__IO uint32_t *)(0xE000EDFCUL))
#define DEMCR_TRCENA      (1UL << 24)

/* 缓存每微秒对应的 CPU 周期数，避免重复除法运算 */
static uint32_t dly_cpu_cycles_per_us = 72U;  /* 默认按 72 MHz 计算 */

/* -------------------------------------------------------------------------- */
/*                          对外接口实现                                      */
/* -------------------------------------------------------------------------- */

/**
 * @brief  初始化 DWT 周期计数器。
 * @note   在 SystemClock_Config() 之后调用一次，
 *          内部读取 SystemCoreClock 自动校准 cycles-per-us。
 */
void Delay_Init(void)
{
    /* 通过调试异常与监控控制寄存器使能 DWT 访问 */
    DEMCR |= DEMCR_TRCENA;

    /* 清零并启动周期计数器 */
    DWT_CYCCNT  = 0U;
    DWT_CTRL   |= DWT_CTRL_CYCCNTENA;

    /* 预计算每微秒对应的 CPU 周期数（四舍五入） */
    dly_cpu_cycles_per_us = (SystemCoreClock + 500000U) / 1000000U;

    /* 防止时钟配置异常时除零 */
    if (dly_cpu_cycles_per_us == 0U) {
        dly_cpu_cycles_per_us = 72U;
    }
}

/**
 * @brief  微秒级阻塞延时（使用 DWT 周期计数器）。
 * @param  us : 延时微秒数
 * @note   延时期间关闭全局中断，防止 ISR 抢占导致时序抖动。
 *         CYCCNT 为 32 位自由运行计数器，无符号差值运算天然处理绕回。
 */
void Delay_us(uint32_t us)
{
    if (us == 0U) { return; }

    const uint32_t target_cycles = us * dly_cpu_cycles_per_us;
    const uint32_t start         = DWT_CYCCNT;

    /* 保存当前中断状态，延时结束后恢复，避免破坏调用者的中断上下文 */
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    while ((DWT_CYCCNT - start) < target_cycles) {
        /* 紧凑自旋等待 */
    }
    if ((primask & 1U) == 0U) {
        __enable_irq();   /* 仅在调用者原本开中断时才恢复 */
    }
}

/**
 * @brief  毫秒级阻塞延时。
 * @param  ms : 延时毫秒数
 * @note   直接调用 HAL_Delay()（底层基于 SysTick），
 *          避免长时间关闭中断，适合大延时场景。
 */
void Delay_ms(uint32_t ms)
{
    if (ms == 0U) { return; }

    HAL_Delay(ms);
}
