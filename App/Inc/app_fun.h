#ifndef _app_fun_H
#define _app_fun_H

#include "stdint.h"

extern uint8_t Temp_Threshold; //温度阈值
extern uint16_t Lux_Threshold; //光照强度阈值
extern uint8_t TS_Threshold; //土壤湿度阈值

void App_Display_Fun(void);
void App_Collection_Task_Fun(void);
void App_Display_Toggle(void);
void App_Key_Scan_Fun(void);
void App_Auto_Water_Fun(void);

#endif
