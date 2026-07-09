/**
 ******************************************************************************
 * @file    bsp_key.c
 * @brief   独立按键驱动实现 —— 状态机轮询 + 软件消抖（支持短按/长按互斥）
 ******************************************************************************
 */

/* 头文件 --------------------------------------------------------------------*/
#include "bsp_key.h"
#include "main.h"               /* OLED_Display_Switch_Key_Pin / Port */
#include "stm32f1xx_hal.h"

/* 私有宏 —— 引脚直接读取（避免 HAL 函数调用开销）--------------------------*/
#define KEY_PIN_READ() \
    ((OLED_Display_Switch_Key_GPIO_Port->IDR & OLED_Display_Switch_Key_Pin) != 0U)

/* 按键状态机定义 ------------------------------------------------------------*/
typedef enum {
    KEY_STATE_IDLE = 0,         /*!< 空闲，等待按下                      */
    KEY_STATE_PRESS_DEBOUNCE,   /*!< 按下消抖中                          */
    KEY_STATE_PRESSED,          /*!< 已确认按下，等待释放/计时           */
    KEY_STATE_RELEASE_DEBOUNCE  /*!< 释放消抖中                          */
} KeyState_t;

/* 私有变量 ------------------------------------------------------------------*/
static KeyState_t key_state = KEY_STATE_IDLE;
static uint8_t    key_debounce_cnt = 0;
static uint8_t    key_short_press_flag = 0;
static uint8_t    key_long_press_flag = 0;
static uint8_t    key_long_press_triggered = 0;  /*!< 同一次按下已触发过长按  */
static uint16_t   key_hold_cnt = 0;               /*!< 持续按住计数器          */

/* -------------------------------------------------------------------------- */
/*                          对外接口实现                                      */
/* -------------------------------------------------------------------------- */

/**
 * @brief  初始化按键驱动状态机。
 */
void Key_Init(void)
{
    key_state = KEY_STATE_IDLE;
    key_debounce_cnt = 0;
    key_short_press_flag = 0;
    key_long_press_flag = 0;
    key_long_press_triggered = 0;
    key_hold_cnt = 0;
}

/**
 * @brief  按键扫描状态机，每 10 ms 调用一次。
 *
 * ## 短按与长按互斥说明
 *   - 快速按下并释放（< 3 s）：触发短按，不触发长按
 *   - 持续按住 ≥ 3 s       ：触发长按，释放后不再触发短按
 *   - 长按触发时机         ：按住达到 3 s 的瞬间立即触发，无需等待释放
 *
 * ## 状态转移图
 *   ┌─────────┐  读到0   ┌──────────────────┐
 *   │  IDLE   │ ───────▶ │ PRESS_DEBOUNCE   │
 *   └─────────┘          └──────────────────┘
 *       ▲                        │ 连续读到0且
 *       │                        │ debounce ≥ 2
 *       │                        ▼
 *       │               ┌──────────────────┐
 *       │               │   PRESSED        │
 *       │               │  (hold_cnt++)    │
 *       │               └──────────────────┘
 *       │                  │ 读到1 │ hold ≥ 300
 *       │                  ▼       ▼
 *       │    ┌────────────────┐  ┌─────────────┐
 *       │    │RELEASE_DEBOUNCE│  │ 触发长按     │
 *       │    └────────────────┘  └─────────────┘
 *       │       │ 连续读到1
 *       └───────┘ (若未触发长按→补发短按)
 *
 * ## 电平逻辑
 *   - 1：高电平 → 按键未按下（上拉电阻作用）
 *   - 0：低电平 → 按键按下
 */
void Key_Scan(void)
{
    uint8_t pin_level = KEY_PIN_READ();  /* 1=释放, 0=按下 */

    switch (key_state) {
        /* ---------- 空闲状态 ---------- */
        case KEY_STATE_IDLE:
            if (pin_level == 0U) {
                key_state = KEY_STATE_PRESS_DEBOUNCE;
                key_debounce_cnt = 0;
            }
            break;

        /* ---------- 按下消抖 ---------- */
        case KEY_STATE_PRESS_DEBOUNCE:
            if (pin_level == 0U) {
                if (++key_debounce_cnt >= KEY_DEBOUNCE_COUNT) {
                    key_state = KEY_STATE_PRESSED;
                    key_hold_cnt = 0;
                    key_long_press_triggered = 0;
                    /* 注意：不立即触发短按，等待释放时判定 */
                }
            } else {
                /* 抖动，回退到空闲 */
                key_state = KEY_STATE_IDLE;
            }
            break;

        /* ---------- 已按下，计时并检测长按 ---------- */
        case KEY_STATE_PRESSED:
            if (pin_level == 1U) {
                /* 按键开始释放 */
                key_state = KEY_STATE_RELEASE_DEBOUNCE;
                key_debounce_cnt = 0;
            } else {
                /* 持续按住，累加计时 */
                if (!key_long_press_triggered) {
                    if (++key_hold_cnt >= KEY_LONG_PRESS_COUNT) {
                        key_long_press_flag = 1;
                        key_long_press_triggered = 1;
                        key_hold_cnt = 0;
                    }
                }
            }
            break;

        /* ---------- 释放消抖 ---------- */
        case KEY_STATE_RELEASE_DEBOUNCE:
            if (pin_level == 1U) {
                if (++key_debounce_cnt >= KEY_DEBOUNCE_COUNT) {
                    key_state = KEY_STATE_IDLE;
                    /* 仅当本次未触发过长按时，才补发短按事件 */
                    if (!key_long_press_triggered) {
                        key_short_press_flag = 1;
                    }
                    /* 重置长按标志，允许下一次按下重新检测 */
                    key_long_press_triggered = 0;
                    key_hold_cnt = 0;
                }
            } else {
                /* 释放过程中的抖动，回退到已按下 */
                key_state = KEY_STATE_PRESSED;
            }
            break;

        /* ---------- 异常保护 ---------- */
        default:
            key_state = KEY_STATE_IDLE;
            key_long_press_triggered = 0;
            key_hold_cnt = 0;
            break;
    }
}

/**
 * @brief  获取短按事件并自动清零。
 */
uint8_t Key_GetShortPress(void)
{
    if (key_short_press_flag) {
        key_short_press_flag = 0;
        return 1;
    }
    return 0;
}

/**
 * @brief  获取长按事件并自动清零。
 */
uint8_t Key_GetLongPress(void)
{
    if (key_long_press_flag) {
        key_long_press_flag = 0;
        return 1;
    }
    return 0;
}
