#include "headfile.h"

BUMP_State_t BUMP_State = BUMP_OFF; // 0: 关闭，1: 打开

void Bump_On(void)
{
  //高电平水泵开
  HAL_GPIO_WritePin(Bump_GPIO_Port, Bump_Pin, GPIO_PIN_SET);
  BUMP_State = BUMP_ON;
}

void Bump_Off(void)
{
  //低电平水泵关
  HAL_GPIO_WritePin(Bump_GPIO_Port, Bump_Pin, GPIO_PIN_RESET);   
  BUMP_State = BUMP_OFF;
}

void Bump_Init(void)
{
  Bump_Off(); // 水泵默认关闭
  BUMP_State = BUMP_OFF;
}