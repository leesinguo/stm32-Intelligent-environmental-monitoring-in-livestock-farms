#include "stm32f10x.h"
#include "led.h"
#include "usart.h"
#include "delay.h"
#include "oled.h"
#include "dht11.h"
#include "onenet.h"
#include "esp8266.h"
#include "mq2.h"
#include "LDR.h"     
#include <string.h>
#include <stdio.h>
#include <stdlib.h> 

#define ESP8266_ONENET_INFO "AT+CIPSTART=\"TCP\",\"mqtts.heclouds.com\",1883\r\n"

// =================【配置参数】=================
#define PROID           "5F3rY4Bt6o"
#define DEVICE_NAME     "D1"

// =================【外部变量】=================
extern char g_reply_id[64];
extern volatile uint8_t g_need_reply;
extern void OneNET_Publish(const char *topic, const char *msg);

// =================【全局变量】=================
// --- 传感器数值 ---
u8 temp = 0, humi = 0;
u16 val_mq2 = 0;     
u16 light_val = 0;   

// --- 阈值设置 ---
u8  limit_temp   = 35;   // 温度上限: 超出触发蜂鸣器报警 + 开启风扇
u16 limit_mq2    = 800;  // 烟雾上限: 超出触发蜂鸣器报警 + 开启风扇
u16 limit_light  = 155;   // 光照下限: 低于此值 PB3 输出高电平

// --- 系统状态 ---
char st[50];
u8 menu_mode = 0; 

// =================【引脚定义】=================
#define BEEP_PIN      GPIO_Pin_5    // PB5: 蜂鸣器报警引脚
#define LIGHT_PIN     GPIO_Pin_3    // PB3: 环境亮度过低输出引脚

// --- 新增：风扇控制引脚 ---
#define FAN_IN1_PIN   GPIO_Pin_12   // PA12: 风扇正极控制
#define FAN_IN2_PIN   GPIO_Pin_15   // PA15: 风扇负极控制

// --- 按键 ---
#define KEY1_PIN      GPIO_Pin_7    // PB7
#define KEY2_PIN      GPIO_Pin_8    // PB8
#define KEY3_PIN      GPIO_Pin_9    // PB9

#define KEY1  GPIO_ReadInputDataBit(GPIOB, KEY1_PIN)
#define KEY2  GPIO_ReadInputDataBit(GPIOB, KEY2_PIN)
#define KEY3  GPIO_ReadInputDataBit(GPIOB, KEY3_PIN)

// =================【底层函数】=================

void EXT_Hardware_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    // 【修改】：增加了 RCC_APB2Periph_GPIOA，开启 A 端口时钟以驱动风扇
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB | RCC_APB2Periph_AFIO, ENABLE);
    
    // 【极度重要】禁用JTAG，释放 PB3 和 PA15 作为普通 IO 口使用
    GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE); 

    // 1. 初始化 GPIOB (蜂鸣器PB5、外部控制输出PB3)
    GPIO_InitStructure.GPIO_Pin = BEEP_PIN | LIGHT_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    
    // 2. 初始化 GPIOA (风扇控制 PA12, PA15)
    GPIO_InitStructure.GPIO_Pin = FAN_IN1_PIN | FAN_IN2_PIN;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // --- 强制开机安全状态 ---
    GPIO_ResetBits(GPIOB, BEEP_PIN);  // 蜂鸣器默认关 (低电平)
    GPIO_ResetBits(GPIOB, LIGHT_PIN); // PB3默认低电平
    // 风扇默认停止 (两者皆低)
    GPIO_ResetBits(GPIOA, FAN_IN1_PIN | FAN_IN2_PIN); 

    // 3. 按键初始化
    GPIO_InitStructure.GPIO_Pin = KEY1_PIN | KEY2_PIN | KEY3_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; 
    GPIO_Init(GPIOB, &GPIO_InitStructure);
}

// =================【核心联动逻辑】=================

void System_Linkage_Control(void)
{
    // 1. 【报警与风扇逻辑】：温度超标 OR 烟雾超标 -> 触发蜂鸣器 + 风扇排风排热
    if (temp > limit_temp || val_mq2 > limit_mq2) {
        GPIO_SetBits(GPIOB, BEEP_PIN);  // 蜂鸣器响(PB5高电平)
        
        // 开启风扇转动：PA12高，PA15低
        GPIO_SetBits(GPIOA, FAN_IN1_PIN);
        GPIO_ResetBits(GPIOA, FAN_IN2_PIN);
    } else {
        GPIO_ResetBits(GPIOB, BEEP_PIN); // 解除报警(PB5低电平)
        
        // 停止风扇转动：两者都是低电平
        GPIO_ResetBits(GPIOA, FAN_IN1_PIN | FAN_IN2_PIN);
    }

    // 2. 【亮度补光逻辑】：环境亮度过低 -> PB3输出高电平
    if (light_val < limit_light) {
        GPIO_SetBits(GPIOB, LIGHT_PIN);  // 开启照明/输出高电平
    } else {
        GPIO_ResetBits(GPIOB, LIGHT_PIN); // 关闭照明/输出低电平
    }
}

// =================【传感器读取】=================
void Read_Sensors(void)
{
    DHT11_Read_Data(&temp, &humi);
    val_mq2 = MQ2_GetData_PPM();     
    light_val = LDR_LuxData();       
}

// =================【UI 界面显示】=================
void UI_Refresh(void)
{
    if(menu_mode == 0) 
    {
        // 第一页：实时监控
        sprintf(st, "T:%2dC  H:%2d%%", temp, humi);
        OLED_ShowString(0, 0, (u8*)st, 16, 1);

        sprintf(st, "Smoke: %4d   ", val_mq2);
        OLED_ShowString(0, 16, (u8*)st, 16, 1);
        
        sprintf(st, "Light: %3d    ", light_val);
        OLED_ShowString(0, 32, (u8*)st, 16, 1);

        // 第四行显示引脚输出状态 (加入了风扇状态显示)
        u8 beep_st = GPIO_ReadOutputDataBit(GPIOB, BEEP_PIN);
        u8 light_st = GPIO_ReadOutputDataBit(GPIOB, LIGHT_PIN);
        u8 fan_st = GPIO_ReadOutputDataBit(GPIOA, FAN_IN1_PIN); // 读PA12判断风扇是否开启
        
        // 使用 1(开) / 0(关) 紧凑显示，防止超出 16 字符限制
        sprintf(st, "ALM:%d LGT:%d FAN:%d", beep_st, light_st, fan_st);
        OLED_ShowString(0, 48, (u8*)st, 16, 1);
    }
    else if(menu_mode == 1) 
    {
        OLED_ShowString(0, 0, "== SET TEMP ==", 16, 1);
        sprintf(st, "Limit: %2d C    ", limit_temp);
        OLED_ShowString(10, 24, (u8*)st, 16, 1);
        OLED_ShowString(0, 48, "K2:+   K3:-", 12, 1);
    }
    else if(menu_mode == 2) 
    {
        OLED_ShowString(0, 0, "== SET SMOKE ==", 16, 1);
        sprintf(st, "Limit: %4d     ", limit_mq2);
        OLED_ShowString(10, 24, (u8*)st, 16, 1);
        OLED_ShowString(0, 48, "K2:+   K3:-", 12, 1);
    }
    else if(menu_mode == 3)
    {
        OLED_ShowString(0, 0, "== SET LIGHT ==", 16, 1);
        sprintf(st, "Limit: %4d     ", limit_light);
        OLED_ShowString(10, 24, (u8*)st, 16, 1);
        OLED_ShowString(0, 48, "K2:+   K3:-", 12, 1);
    }
}

// 按键扫描
u8 KEY_Scan(void)
{
    static u8 key_up = 1; 
    if(KEY1==1 && KEY2==1 && KEY3==1) { key_up = 1; return 0; }
    if(key_up == 1) {
        delay_ms(15); 
        key_up = 0;   
        if(KEY1==0) return 1; 
        else if(KEY2==0) return 2; 
        else if(KEY3==0) return 3; 
    }
    return 0;
}

// =================【网络数据接收处理】=================
void Check_Network_Data(void)
{
    unsigned char *dataPtr = ESP8266_GetIPD(2); 
    extern void OneNet_RevPro(unsigned char *cmd);
    if(dataPtr != NULL) OneNet_RevPro(dataPtr);

    if(g_need_reply == 1)
    {
        char topic_buf[128], payload_buf[256];
        snprintf(topic_buf, sizeof(topic_buf), "$sys/%s/%s/thing/property/set_reply", PROID, DEVICE_NAME);
        snprintf(payload_buf, sizeof(payload_buf), "{\"id\":\"%s\",\"code\":200,\"msg\":\"success\",\"data\":{}}", g_reply_id);
        OneNET_Publish(topic_buf, payload_buf);
        g_need_reply = 0; 
    }
}

// =================【主函数】=================
int main(void)
{
    u16 upload_cnt = 0;
    u8 key_val = 0;
    
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    Delay_Init();
    Usart1_Init(115200); 
    Usart2_Init(115200); 
    
    MQ2_Init();
    LDR_Init();         
    EXT_Hardware_Init(); 
    OLED_Init();            
    while(DHT11_Init()) { 
        OLED_ShowString(0, 0, "DHT11 Error!  ", 16, 1);
        OLED_Refresh();
        delay_ms(1000); 
    } 
    
    OLED_Clear();
    OLED_ShowString(0, 0, "System Init...", 16, 1);
    OLED_ShowString(0, 24, "Connect WIFI...", 16, 1);
    OLED_Refresh(); 

    ESP8266_Init();
    OLED_ShowString(0, 24, "Connect Server ", 16, 1);
    OLED_Refresh();

    while(ESP8266_SendCmd(ESP8266_ONENET_INFO, "CONNECT")) delay_ms(500);
    extern _Bool OneNet_DevLink(void);
    while(OneNet_DevLink()) delay_ms(500);
    extern void OneNET_Subscribe(void);
    OneNET_Subscribe();
    
    OLED_Clear(); 

    while(1)
    {
        Read_Sensors();
        
        key_val = KEY_Scan();
        if(key_val == 1) { 
            menu_mode++;
            if(menu_mode > 3) menu_mode = 0;
            OLED_Clear();
        }
        else if(key_val == 2) { 
            if(menu_mode == 1) limit_temp++;
            else if(menu_mode == 2) limit_mq2 += 10;
            else if(menu_mode == 3) limit_light += 10;
        }
        else if(key_val == 3) { 
            if(menu_mode == 1 && limit_temp > 0) limit_temp--;
            else if(menu_mode == 2 && limit_mq2 >= 10) limit_mq2 -= 10;
            else if(menu_mode == 3 && limit_light >= 10) limit_light -= 10;
        }

        // 调用严格分离的联动控制 (风扇与报警)
        System_Linkage_Control();

        upload_cnt++;
        if(upload_cnt >= 10) 
        {
            upload_cnt = 0;
            if(menu_mode == 0) { OLED_ShowString(120, 0, "*", 12, 1); OLED_Refresh(); }
            
            Check_Network_Data(); 
            extern void OneNet_SendData(void);
            OneNet_SendData();  
            
            if(menu_mode == 0) OLED_ShowString(120, 0, " ", 12, 1);
        }

        UI_Refresh(); 
        OLED_Refresh();
        delay_ms(100); 
    }
}