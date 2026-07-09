#include "headfile.h"

DHT11_Data dht11_data = {50, 25};
uint16_t   bh1750_lux = 0;
uint8_t    ts_percent = 0;
uint8_t    water_state = 0;

uint8_t Temp_Threshold = 30; //温度阈值
uint16_t Lux_Threshold = 300; //光照强度阈值
uint8_t TS_Threshold = 40; //土壤湿度阈值

/* 显示界面状态 —— 文件作用域，供 App_Display_Fun 与 App_Display_Toggle 共享 */
static uint8_t display_interface_switching_flag = 0;
static uint8_t display_fixed_content = 0;

/**
 * @brief  数据采集任务函数 —— 周期读取各传感器数据，更新全局变量供 OLED 显示。
 */
void App_Collection_Task_Fun(void)
{
    /* 1. 读取 DHT11 温湿度 */
    DHT11_Read(&dht11_data);

    /* 2. 读取 BH1750 光照强度 */
    BH1750_Read(&bh1750_lux);

    /* 3. 读取土壤湿度 */
    TS_ReadPercent(&ts_percent);

    /* 4. 读取水位状态 */
    WATER_Read(&water_state);
}

/**
 * @brief  切换 OLED 显示界面。
 * @note   由按键任务调用，循环切换两个界面，并触发固定内容重绘。
 */
void App_Display_Toggle(void)
{
    display_interface_switching_flag = (display_interface_switching_flag + 1) % 3;
    display_fixed_content = 0;  /* 清标志，触发新界面的固定文字重绘 */
}

/**
 * @brief  按键扫描任务函数 —— 扫描按键并处理短按/长按逻辑。
 * @note   由 KeyScanTask 周期性调用，短按切换显示界面，长按切换水泵。
 */
void App_Key_Scan_Fun(void)
{
    Key_Scan();
    if (Key_GetShortPress()) {
        App_Display_Toggle();
    }
    if (Key_GetLongPress()) {
        if (BUMP_State == BUMP_ON) {
            Bump_Off();
        } else {
            Bump_On();
        }
        ESP8266_RequestPubPump();
    }
}

void App_Display_Fun(void)
{
    //显示温湿度、光照强度界面
    if(display_interface_switching_flag==0)
    {
        //固定文字显示
        if(display_fixed_content==0)
        {
            OLED_Clear();
            OLED_ShowSystemString(1); // 第一行显示系统名称
            OLED_ShowChinese(2, 1, 6); OLED_ShowChinese(2, 2, 8);
            OLED_ShowChar(2,5,':');OLED_ShowChinese(2,5,25);   // 第二行显示"温度:  ℃"
            OLED_ShowChinese(3, 1, 7); OLED_ShowChinese(3, 2, 8);
            OLED_ShowChar(3,5,':');OLED_ShowString(3,9,"%RH"); // 第三行显示"湿度:  %RH"
            OLED_ShowChinese(4,1,9);OLED_ShowChinese(4,2,10);
            OLED_ShowChinese(4,3,11);OLED_ShowChinese(4,4,12);
            OLED_ShowChar(4,9,':');OLED_ShowString(4,15,"lx");// 第四行显示"光照强度:  lx"
            display_fixed_content=1;
        }
        //动态数据更新
        OLED_ShowNum(2, 7, dht11_data.temperature, 2); // 显示温度
        OLED_ShowNum(3, 7, dht11_data.humidity, 2); // 显示湿度
        OLED_ShowNum(4, 10, bh1750_lux, 5); // 显示光照强度
    }
    //显示土壤湿度、水位状态、水泵运行状态界面
    else if(display_interface_switching_flag==1)
    {
        //固定文字显示
        if(display_fixed_content==0)
        {
            OLED_Clear();
            OLED_ShowSystemString(1); // 第一行显示系统名称
            OLED_ShowChinese(2,1,13);OLED_ShowChinese(2,2,14);
            OLED_ShowChinese(2,3,15);OLED_ShowChinese(2,4,16);
            OLED_ShowChar(2,9,':');OLED_ShowString(2,14,"%");   // 第二行显示"土壤湿度:  %"
            OLED_ShowChinese(3,1,17);OLED_ShowChinese(3,2,18);
            OLED_ShowChinese(3,3,32);OLED_ShowChinese(3,4,33);
            OLED_ShowChar(3,9,':');// 第三行显示"水位状态:  "
            OLED_ShowChinese(4,1,21);OLED_ShowChinese(4,2,22);
            OLED_ShowChinese(4,3,32);OLED_ShowChinese(4,4,33);
            OLED_ShowChar(4,9,':');// 第四行显示"水泵状态:  "
            display_fixed_content=1;
        }
        //动态数据更新
        OLED_ShowNum(2, 11, ts_percent, 3); // 显示土壤湿度
        if(water_state == WATER_DRY)    //水位状态
        {
            OLED_ShowChinese(3, 6, 36); 
            OLED_ShowChinese(3, 7, 37);//显示"缺水"
        }
        else
        {
            OLED_ShowChinese(3, 6, 34); 
            OLED_ShowChinese(3, 7, 35);//显示"正常"
        }
        if(BUMP_State == BUMP_ON) //水泵状态
        {
            OLED_ShowChinese(4, 6, 26);//显示"开"
        }
        else
        {
            OLED_ShowChinese(4, 6, 27);//显示"关"
        }
    }
    //阈值显示界面
    else if(display_interface_switching_flag==2)
    {
        //固定文字显示
        if(display_fixed_content==0)
        {
            OLED_Clear();
            OLED_ShowChinese(1,3,28);OLED_ShowChinese(1,4,29);
            OLED_ShowChinese(1,5,30);OLED_ShowChinese(1,6,31);
            OLED_ShowChinese(2, 1, 6); OLED_ShowChinese(2, 2, 8);
            OLED_ShowChar(2,5,':');OLED_ShowChinese(2,5,25);   // 第二行显示"温度:  ℃"
            OLED_ShowChinese(3,1,9);OLED_ShowChinese(3,2,10);
            OLED_ShowChinese(3,3,11);OLED_ShowChinese(3,4,12);
            OLED_ShowChar(3,9,':');OLED_ShowString(3,15,"lx");// 第三行显示"光照强度:  lx"
            OLED_ShowChinese(4,1,13);OLED_ShowChinese(4,2,14);
            OLED_ShowChinese(4,3,15);OLED_ShowChinese(4,4,16);
            OLED_ShowChar(4,9,':');OLED_ShowString(4,14,"%");   // 第四行显示"土壤湿度:  %"
            display_fixed_content=1;
        }
        //动态数据更新
        OLED_ShowNum(2, 7, Temp_Threshold, 2); // 显示温度阈值
        OLED_ShowNum(3, 10, Lux_Threshold, 5); // 显示光照强度阈值
        OLED_ShowNum(4, 11, TS_Threshold, 3); // 显示土壤湿度阈值
    }
}

extern osTimerId_t AutoWaterTimerHandle;
void App_Auto_Water_Fun(void)
{
    if (dht11_data.temperature > Temp_Threshold &&  //环境温度高于阈值
        bh1750_lux > Lux_Threshold &&               //光照强度高于阈值
        ts_percent < TS_Threshold  &&               //土壤湿度低于阈值
        BUMP_State != BUMP_ON)                      //水泵没有开启
    {
        Bump_On();  //满足条件开启水泵
        osTimerStart(AutoWaterTimerHandle, pdMS_TO_TICKS(5000)); //启动软件定时器5s
        ESP8266_RequestPubPump();   //回传状态
    }
}

void AutoWaterCallback(void *argument)
{
  /* USER CODE BEGIN AutoWaterCallback */
  (void)argument;
  Bump_Off();  //定时器到时关闭水泵
  ESP8266_RequestPubPump();   //回传状态
  /* USER CODE END AutoWaterCallback */
}