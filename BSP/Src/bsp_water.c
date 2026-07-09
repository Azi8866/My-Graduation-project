/**
 ******************************************************************************
 * @file    bsp_water.c
 * @brief   非接触式水位/液位检测传感器 —— GPIO 数字输入驱动
 *
 * ## 传感器工作原理
 *  ┌──────────────────────────────────────────────────────────────┐
 *  │  传感器基于**电感/电容感应**原理，通过高频电磁场穿透非金属     │
 *  │  容器壁来检测内部液位变化。                                   │
 *  │                                                               │
 *  │  容器内有液体 : 介质介电常数 ≠ 空气 → 电磁场被吸收/扰动       │
 *  │                → 内部比较器触发 → DO = 0（低电平）→ 有液体    │
 *  │  容器内无液体 : 电磁场保持基准值 → DO = 1（高电平）           │
 *  │                → 无液体                                       │
 *  │                                                               │
 *  │  ★ DO 为数字输出，低电平有效：0 = 有液体，1 = 无液体          │
 *  │  ★ PC15 配置为上拉输入模式，确保无液体/传感器未贴紧时          │
 *  │    读到确定的高电平                                          │
 *  │  ★ 感应距离约 3–4.5 mm，可贴于非金属容器外壁使用             │
 *  │  ★ 金属容器不可用（电磁场被屏蔽，无法穿透）                   │
 *  └──────────────────────────────────────────────────────────────┘
 *
 * ## 数据流程
 *  ┌─────────────┐    ┌──────────────┐    ┌───────────────────┐
 *  │ 电磁场感应  │───▶│ 信号处理电路 │───▶│ DO 数字输出       │
 *  │ (液位→介电  │    │ (阈值可调)   │    │ (L=有液, H=无液)  │
 *  │  常数变化)  │    │              │    │                   │
 *  └─────────────┘    └──────────────┘    └─────────┬─────────┘
 *                                                   │
 *                          ┌────────────────────────┘
 *                          ▼
 *  ┌──────────────────────────────────────────────────────────────┐
 *  │  WATER_Read() : N 次采样 → 全一致判定 → 更新/保持状态        │
 *  │  WATER_IsWaterDetected() : 直接读引脚 → 0/1 返回             │
 *  └──────────────────────────────────────────────────────────────┘
 *
 * ## 消抖策略
 *   连续采样 WATER_DEBOUNCE_COUNT 次（默认 5 次），每次间隔
 *   WATER_DEBOUNCE_INTERVAL 毫秒（默认 1 ms）：
 *   - 若所有采样结果一致，则确认为有效电平，更新 `last_valid_state`
 *   - 若存在不一致，则返回 `last_valid_state`，丢弃本次抖动数据
 *   该策略能有效抑制液面波动、电磁干扰等瞬时扰动。
 *
 * ## 安装注意事项
 *   - 传感器感应面需紧贴容器外壁，间隙不超过 3–4.5 mm。
 *   - 容器材质必须为非金属（塑料、玻璃、陶瓷等均可）。
 *   - 若容器壁较厚，可调节板载电位器提高灵敏度。
 *   - 传感器本身不接触液体，无电化学腐蚀，适合长期连续工作。
 *   - 供电电压 3.3–5V，与 MCU 供电保持一致即可。
 ******************************************************************************
 */

/* 头文件 --------------------------------------------------------------------*/
#include "bsp_water.h"
#include "main.h"               /* WATER_DETECT_Pin / WATER_DETECT_GPIO_Port */
#include "stm32f1xx_hal.h"

/* 私有宏 — 引脚操作 ---------------------------------------------------------*/

/**
 * @brief  直接读取 WATER_DETECT 引脚的电平。
 * @retval 1 — 引脚为高电平（无液体）
 * @retval 0 — 引脚为低电平（有液体）
 * @note   直接访问 IDR 寄存器以避免 HAL_GPIO_ReadPin() 的函数调用开销，
 *         同时便于在中断上下文中使用。
 */
#define WATER_PIN_READ() \
    ((WATER_DETECT_GPIO_Port->IDR & WATER_DETECT_Pin) != 0U)

/* 私有变量 —— 消抖状态缓存 --------------------------------------------------*/

/**
 * @brief  上一次确认有效的水位状态。
 * @note   初始值设为 WATER_DRY（0 = 无液体），上电默认认为无液体。
 *         在 WATER_Init() 中会被首次读取覆盖。
 */
static uint8_t water_last_valid_state = WATER_DRY;

/* -------------------------------------------------------------------------- */
/*                          对外接口实现                                      */
/* -------------------------------------------------------------------------- */

/**
 * @brief  初始化水位检测传感器。
 * @note   将 PC15（WATER_DETECT_Pin）配置为带上拉的输入模式。
 *
 *   ## 配置说明
 *   - Mode  = GPIO_MODE_INPUT      : 数字输入模式
 *   - Pull  = GPIO_PULLUP          : 内部上拉，确保传感器输出高阻态
 *                                    或未检测到液体时读到确定的高电平
 *   - Speed = GPIO_SPEED_FREQ_LOW  : 低频信号，无需高速
 *
 *   上拉电阻确保当传感器 DO 输出为高阻态或未检测到液体时，
 *   引脚读取到确定的逻辑 1（即无液体状态），避免浮空引脚误判。
 *
 *   初始化完成后立即读取一次引脚状态作为消抖缓存的初始值。
 */
void WATER_Init(void)
{
    GPIO_InitTypeDef gpio_cfg = {0};

    gpio_cfg.Pin   = WATER_DETECT_Pin;
    gpio_cfg.Mode  = GPIO_MODE_INPUT;
    gpio_cfg.Pull  = GPIO_PULLUP;       /* 无液体/传感器未触发时读到高电平 */
    gpio_cfg.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(WATER_DETECT_GPIO_Port, &gpio_cfg);

    /*
     * 等待 GPIO 电平稳定后读取一次，作为消抖缓存的初始值。
     * 短暂延时（1 ms）确保引脚电平在配置变更后已充分建立。
     */
    HAL_Delay(1);

    /*
     * 传感器 DO 输出逻辑：低电平 = 检测到液体，高电平 = 无液体。
     * 因此 WATER_PIN_READ() 返回 0 表示有液体 → 存入 WATER_DETECTED。
     */
    if (WATER_PIN_READ() == 0U) {
        water_last_valid_state = WATER_DETECTED;
    } else {
        water_last_valid_state = WATER_DRY;
    }
}

/**
 * @brief  读取水位状态（带消抖滤波）。
 * @param  state : [出] 水位状态
 * @retval WATER_OK           读取成功
 * @retval WATER_ERR_PARAM    参数无效（state 为 NULL）
 *
 * @note
 *   ## 消抖算法
 *   1. 连续采样 WATER_DEBOUNCE_COUNT 次，每次间隔
 *      WATER_DEBOUNCE_INTERVAL 毫秒。
 *   2. 统计采样中低电平（有液体）的次数。
 *   3. 若所有采样一致（全 0 或全 1）→ 确认为有效状态，
 *      更新 `water_last_valid_state`。
 *   4. 若存在不一致 → 视为抖动/干扰，返回 `water_last_valid_state`。
 *   5. 将最终状态写入 *state。
 *
 *   ## 阻塞时间
 *   WATER_DEBOUNCE_COUNT × WATER_DEBOUNCE_INTERVAL ≈ 5 ms（默认配置），
 *   对系统调度影响极小。
 */
uint8_t WATER_Read(uint8_t *state)
{
    /* --- 参数合法性检查 --- */
    if (state == NULL) {
        return WATER_ERR_PARAM;
    }

    uint8_t low_count  = 0U;    /* 低电平（有液体）采样计数             */
    uint8_t high_count = 0U;    /* 高电平（无液体）采样计数             */

    /* --- 连续采样 WATER_DEBOUNCE_COUNT 次 --- */
    for (uint8_t i = 0U; i < WATER_DEBOUNCE_COUNT; i++) {
        if (WATER_PIN_READ() == 0U) {
            low_count++;        /* 低电平 → 有液体 */
        } else {
            high_count++;       /* 高电平 → 无液体 */
        }

        /*
         * 采样间隔：最后一次采样后无需延时，避免不必要的阻塞。
         */
        if (i < (WATER_DEBOUNCE_COUNT - 1U)) {
            HAL_Delay(WATER_DEBOUNCE_INTERVAL);
        }
    }

    /* --- 消抖判定：所有采样一致 → 更新有效状态 --- */
    if (low_count == WATER_DEBOUNCE_COUNT) {
        /* 全部低电平 → 确认有液体 */
        water_last_valid_state = WATER_DETECTED;
    } else if (high_count == WATER_DEBOUNCE_COUNT) {
        /* 全部高电平 → 确认无液体 */
        water_last_valid_state = WATER_DRY;
    }
    /*
     * 否则存在不一致（抖动），不更新 water_last_valid_state，
     * 直接返回上一次确认的有效值。
     */

    *state = water_last_valid_state;
    return WATER_OK;
}

/**
 * @brief  快速查询是否检测到液体（无消抖，直接读引脚）。
 * @retval 1 — 检测到液体
 * @retval 0 — 无液体
 * @note   单次读取 PC15，不做任何滤波。
 *         用于中断中快速判断，或作为主循环的高频预检。
 *         如果连续查询，建议上层自行实现滤波逻辑。
 */
uint8_t WATER_IsWaterDetected(void)
{
    /*
     * 传感器 DO 输出逻辑：低电平有效。
     * WATER_PIN_READ() 返回 0（低电平）→ 有液体 → 返回 1。
     */
    return (WATER_PIN_READ() == 0U) ? 1U : 0U;
}
