/**
 ******************************************************************************
 * @file    bsp_ts.c
 * @brief   土壤湿度传感器 —— ADC 协议驱动
 *
 * ## 土壤湿度传感器工作原理
 *  ┌──────────────────────────────────────────────────────────────┐
 *  │  传感器采用电阻式探针，两根电极插入土壤。                       │
 *  │                                                               │
 *  │  干燥土壤 : 电导率低 → 探针电阻大 → AO 输出电压高 → ADC 值大   │
 *  │  湿润土壤 : 电导率高 → 探针电阻小 → AO 输出电压低 → ADC 值小   │
 *  │                                                               │
 *  │  ★ ADC 值与湿度呈反比：悬空 ≈ 4095（0%），浸水 ≈ 0（100%）     │
 *  │                                                               │
 *  │  传感器内部为 LM393 比较器 + 电位器，AO 输出模拟电压，          │
 *  │  DO 输出数字开关量（阈值由电位器调节）。本驱动仅使用 AO 通道。   │
 *  └──────────────────────────────────────────────────────────────┘
 *
 * ## 数据流程
 *  ┌─────────────┐    ┌──────────────┐    ┌────────────────────┐
 *  │ 土壤探针    │───▶│ AO 模拟电压  │───▶│ ADC1_IN2 (PA2)     │
 *  │ (电阻变化)  │    │ (0 ~ 3.3V)   │    │ 12-bit: 0 ~ 4095  │
 *  └─────────────┘    └──────────────┘    └────────────────────┘
 *                                                 │
 *                      ┌──────────────────────────┘
 *                      ▼
 *  ┌──────────────────────────────────────────────────────────────┐
 *  │  TS_ReadRaw() : N 次采样 → 丢弃最大/最小值 → 算术平均         │
 *  │  TS_ReadPercent() : 平均 ADC 值 → 线性映射 → [0, 100] %     │
 *  └──────────────────────────────────────────────────────────────┘
 *
 * ## 湿度映射公式
 *   humidity(%) = (TS_ADC_AIR - adc_avg) × 100 / (TS_ADC_AIR - TS_ADC_WATER)
 *
 *   例如：TS_ADC_AIR = 4000, TS_ADC_WATER = 800
 *         adc_avg = 2400
 *         humidity = (4000 - 2400) × 100 / (4000 - 800) = 50 %
 *
 *   ★ ADC 值越小 = 越湿，ADC 值越大 = 越干（传感器 AO 输出与湿度反比）
 *
 * ## 注意事项
 *  - 传感器探针不可长期通电，建议每次读取完成后短暂断电或
 *    仅在需要时触发 ADC 采样，以减缓电极氧化。
 *  - 不同土壤类型（沙土/黏土/腐殖土）的基准值差异较大，
 *    实际使用前请对 TS_ADC_AIR / TS_ADC_WATER 进行标定。
 *  - ADC 采样时间为 1.5 周期（ST 默认），对低频模拟信号足够。
 *  - 供电电压 3.3V 或 5V 均可，但会影响 ADC 满量程对应关系，
 *    建议与 MCU 模拟供电 AVDD 保持一致。
 ******************************************************************************
 */

/* 头文件 --------------------------------------------------------------------*/
#include "bsp_ts.h"
#include "main.h"           /* TS_DATA_Pin / TS_DATA_GPIO_Port 引脚定义 */
#include "adc.h"            /* hadc1 句柄与 MX_ADC1_Init() 声明         */
#include "stm32f1xx_hal.h"

/* 私有常量 — ADC 转换参数 ---------------------------------------------------*/

/**
 * @brief  ADC 单次转换超时时间（毫秒）。
 *         STM32F1 ADC 在 12 MHz 时钟下完成一次转换约 1–2 µs，
 *         100 ms 的超时极其充裕，用于防止 HAL 阻塞卡死。
 */
#define TS_ADC_TIMEOUT_MS   100U

/**
 * @brief  是否启用"丢弃最大最小值后取平均"策略。
 *         当 TS_SAMPLE_COUNT ≥ 3 时，开启此策略可提高抗脉冲干扰能力。
 */
#define TS_USE_TRIM_MEAN    1U

/* 私有宏 — 工具 -------------------------------------------------------------*/

/** @brief  判断一个数是否为偶数（用于中位选择） */
#define IS_EVEN(n)          (((n) & 1U) == 0U)

/* -------------------------------------------------------------------------- */
/*                       静态辅助函数 —— ADC 单次读取                          */
/* -------------------------------------------------------------------------- */

/**
 * @brief  触发一次 ADC 转换并返回原始值。
 * @param  value : [出] ADC 单次转换结果（0–4095）
 * @retval TS_OK      转换成功
 * @retval TS_ERR_ADC 转换超时
 * @note   每次调用执行一次完整的"启动 → 轮询等待 → 读取结果"流程。
 *         对于连续多次采样，直接循环调用本函数即可。
 */
static uint8_t TS_ADC_SingleRead(uint16_t *value)
{
    /* --- 启动 ADC 转换 --- */
    if (HAL_ADC_Start(&hadc1) != HAL_OK) {
        return TS_ERR_ADC;
    }

    /* --- 等待转换完成（阻塞，最大 TS_ADC_TIMEOUT_MS 毫秒） --- */
    HAL_StatusTypeDef status = HAL_ADC_PollForConversion(&hadc1, TS_ADC_TIMEOUT_MS);
    if (status != HAL_OK) {
        HAL_ADC_Stop(&hadc1);
        return TS_ERR_ADC;
    }

    /* --- 读取转换结果 --- */
    *value = (uint16_t)HAL_ADC_GetValue(&hadc1);

    /* --- 停止 ADC（单次模式，每次都需要重新 Start） --- */
    HAL_ADC_Stop(&hadc1);

    return TS_OK;
}

/* -------------------------------------------------------------------------- */
/*                          对外接口实现                                      */
/* -------------------------------------------------------------------------- */

/**
 * @brief  初始化土壤湿度传感器。
 * @note   执行 ADC 自校准以消除内部电容失配导致的偏移误差。
 *         校准必须在 ADC 已初始化（MX_ADC1_Init 之后）且处于关闭状态时进行。
 *         如需使用自定义的 TS_ADC_AIR / TS_ADC_WATER 标定值，
 *         请在 bsp_ts.h 中或编译选项中覆盖对应宏定义。
 */
void TS_Init(void)
{
    /*
     * HAL_ADCEx_Calibration_Start() 是 STM32F1 HAL 库提供的
     * ADC 自校准函数。它在内部执行：
     *   1. 复位 ADC 校准寄存器
     *   2. 执行校准序列
     *   3. 将校准系数写入 ADC 内部寄存器
     *
     * 注意：校准前 ADC 必须处于关闭状态（ADON = 0），
     *       MX_ADC1_Init() 完成后 ADC 默认关闭，无需额外操作。
     */
    HAL_ADCEx_Calibration_Start(&hadc1);
}

/**
 * @brief  读取 ADC 原始值（多次采样，丢弃最大最小值后取平均）。
 * @param  raw : [出] 平均后的 ADC 原始值（12 位，范围 0–4095）
 * @retval TS_OK           读取成功
 * @retval TS_ERR_PARAM    参数无效
 * @retval TS_ERR_ADC      所有采样均失败
 * @note
 *   ## 滤波策略
 *   1. 循环采样 TS_SAMPLE_COUNT 次
 *   2. 若 TS_USE_TRIM_MEAN 启用且采样次数 ≥ 3：
 *      将采样数组排序，丢弃最大值和最小值，对剩余值取平均
 *   3. 否则直接算术平均
 *
 *   该策略对偶发性脉冲干扰（如电机启停、电源纹波）有良好的抑制效果。
 */
uint8_t TS_ReadRaw(uint16_t *raw)
{
    /* --- 参数合法性检查 --- */
    if (raw == NULL) {
        return TS_ERR_PARAM;
    }

    uint16_t samples[TS_SAMPLE_COUNT];
    uint8_t  valid_count = 0U;

    /* --- 循环采样 --- */
    for (uint8_t i = 0U; i < TS_SAMPLE_COUNT; i++) {
        uint16_t val;
        if (TS_ADC_SingleRead(&val) == TS_OK) {
            samples[valid_count] = val;
            valid_count++;
        }
        /* 单次失败不中断，继续尝试剩余采样 */
    }

    /* --- 无有效采样 → 返回错误 --- */
    if (valid_count == 0U) {
        *raw = 0U;
        return TS_ERR_ADC;
    }

    /* --- 对有效采样值排序（插入排序，数据量小，开销低） --- */
    for (uint8_t i = 1U; i < valid_count; i++) {
        uint16_t key = samples[i];
        int16_t  j   = (int16_t)i - 1;
        while (j >= 0 && samples[j] > key) {
            samples[j + 1U] = samples[j];
            j--;
        }
        samples[j + 1U] = key;
    }

    /* --- 计算平均值 --- */
    uint32_t sum = 0U;
    uint8_t  start = 0U;
    uint8_t  end   = valid_count;

#if TS_USE_TRIM_MEAN
    /*
     * 丢弃最大/最小值（仅当有效采样数 ≥ 3 时）。
     * 对于 1–2 个采样，丢弃会导致样本过少，直接全量平均。
     */
    if (valid_count >= 3U) {
        start = 1U;
        end   = valid_count - 1U;
    }
#endif /* TS_USE_TRIM_MEAN */

    for (uint8_t i = start; i < end; i++) {
        sum += samples[i];
    }

    *raw = (uint16_t)(sum / (uint32_t)(end - start));

    return TS_OK;
}

/**
 * @brief  读取土壤湿度百分比。
 * @param  percent : [出] 土壤湿度百分比（0–100 %，钳制后）
 * @retval TS_OK           读取成功
 * @retval TS_ERR_PARAM    参数无效
 * @retval TS_ERR_ADC      ADC 读取失败
 *
 * @note
 *   ## 线性映射公式（反比修正）
 *     percent = (TS_ADC_AIR - raw) × 100 / (TS_ADC_AIR - TS_ADC_WATER)
 *
 *   ## 钳制处理
 *     传感器在某些工况下可能输出超出标定范围的 ADC 值：
 *     - 若 raw > TS_ADC_AIR   → percent = 0 %   （比悬空还干）
 *     - 若 raw < TS_ADC_WATER → percent = 100 % （比浸水还湿）
 *
 *   ## 标定建议
 *     1. 传感器悬空（空气中）读取若干次取平均 → TS_ADC_AIR
 *     2. 传感器完全浸入水中读取若干次取平均 → TS_ADC_WATER
 *     3. 将标定值填入 bsp_ts.h 的 TS_ADC_AIR / TS_ADC_WATER 宏定义
 */
uint8_t TS_ReadPercent(uint8_t *percent)
{
    /* --- 参数合法性检查 --- */
    if (percent == NULL) {
        return TS_ERR_PARAM;
    }

    /* --- 获取 ADC 平均值 --- */
    uint16_t raw;
    uint8_t  ret = TS_ReadRaw(&raw);
    if (ret != TS_OK) {
        *percent = 0U;
        return ret;
    }

    /* --- 钳制到 [TS_ADC_WATER, TS_ADC_AIR] 区间 --- */
    uint16_t clamped = raw;
    if (clamped > TS_ADC_AIR) {
        clamped = TS_ADC_AIR;       /* 比悬空还干 → 视为完全干燥 */
    } else if (clamped < TS_ADC_WATER) {
        clamped = TS_ADC_WATER;     /* 比浸水还湿 → 视为完全浸水 */
    }

    /* --- 线性映射到 0–100 %（反比公式） --- */
    uint32_t numerator   = (uint32_t)(TS_ADC_AIR - clamped) * 100U;
    uint32_t denominator = (uint32_t)(TS_ADC_AIR - TS_ADC_WATER);

    /*
     * 分母不可能为 0（TS_ADC_AIR > TS_ADC_WATER），
     * 但若用户误配置导致相等，此处防御性返回 0。
     */
    if (denominator == 0U) {
        *percent = 0U;
        return TS_OK;
    }

    uint8_t result = (uint8_t)(numerator / denominator);

    /* --- 二次钳制（保证输出严格在 [0, 100]） --- */
    if (result < TS_PERCENT_MIN) {
        result = TS_PERCENT_MIN;
    } else if (result > TS_PERCENT_MAX) {
        result = TS_PERCENT_MAX;
    }

    *percent = result;
    return TS_OK;
}
