#include "mq135.h"
#include "delay.h" // 确保包含delay头文件，虽然我们去掉了延时，但在其他地方可能用到
#include "math.h"  // 用于 pow 函数

/*****************辰哥单片机设计******************
											STM32
 * 文件			:	MQ-135空气质量传感器c文件                    
 * 版本			: V1.0
 * 日期			: 2024.8.23
 * MCU			:	STM32F103C8T6
 * 接口			:	见代码							
 * IP账号		:	辰哥单片机设计
 * 作者			:	辰哥 
 * 工作室		: 异方辰电子工作室
**********************BEGIN***********************/

void MQ135_Init(void)
{
	#if MODE
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		
		RCC_APB2PeriphClockCmd (MQ135_AO_GPIO_CLK, ENABLE );	// 打开 ADC IO端口时钟
		GPIO_InitStructure.GPIO_Pin = MQ135_AO_GPIO_PIN;		// 配置 ADC IO 引脚模式
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;		    // 设置为模拟输入
		
		GPIO_Init(MQ135_AO_GPIO_PORT, &GPIO_InitStructure);		// 初始化 ADC IO

		ADCx_Init();
	}
	#else
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		
		RCC_APB2PeriphClockCmd (MQ135_DO_GPIO_CLK, ENABLE );	// 打开连接 传感器DO 的单片机引脚端口时钟
		GPIO_InitStructure.GPIO_Pin = MQ135_DO_GPIO_PIN;		// 配置连接 传感器DO 的单片机引脚模式
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;			// 设置为上拉输入
		
		GPIO_Init(MQ135_DO_GPIO_PORT, &GPIO_InitStructure);		// 初始化 
		
	}
	#endif
}

#if MODE
uint16_t MQ135_ADC_Read(void)
{
	//设置指定ADC的规则组通道，采样时间
	return ADC_GetValue(ADC_CHANNEL, ADC_SampleTime_55Cycles5);
}
#endif

uint16_t MQ135_GetData(void)
{
	#if MODE
	uint32_t tempData = 0;
	
	// 【修改点】移除了 delay_ms(5)，改为快速连续采样
	for (uint8_t i = 0; i < MQ135_READ_TIMES; i++)
	{
		tempData += MQ135_ADC_Read();
	}

	tempData /= MQ135_READ_TIMES;
	return (uint16_t)tempData;
	
	#else
	uint16_t tempData;
	tempData = !GPIO_ReadInputDataBit(MQ135_DO_GPIO_PORT, MQ135_DO_GPIO_PIN);
	return tempData;
	#endif
}

float MQ135_GetData_PPM(void)
{
	#if MODE
	float tempData = 0;
	
	// 【修改点】移除了 delay_ms(5)
	for (uint8_t i = 0; i < MQ135_READ_TIMES; i++)
	{
		tempData += MQ135_ADC_Read();
	}
	tempData /= MQ135_READ_TIMES;
	
	float Vol = (tempData * 5 / 4096);
    // 防止除以0
    if(Vol == 0) Vol = 0.001; 
    
	float RS = (5 - Vol) / (Vol * 0.5);
	float R0 = 6.64;
	
	float ppm = pow(11.5428 * R0 / RS, 0.6549f);
	
	return ppm;
	#endif
}