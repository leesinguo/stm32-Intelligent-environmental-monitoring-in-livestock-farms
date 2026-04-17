#include "rain.h"
#include "delay.h" 

/*****************辰哥单片机设计******************
											STM32
 * 文件			:	雨滴传感器c文件                    
 * 版本			: V1.0
 * 日期			: 2025.1.28
 * MCU			:	STM32F103C8T6
 * 接口			:	见代码											
 * IP账号		:	辰哥单片机设计
 * 作者			:	辰哥 
 * 工作室		: 异方辰电子工作室
**********************BEGIN***********************/

void RAIN_Init(void)
{
	#if MODE
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		
		RCC_APB2PeriphClockCmd (RAIN_AO_GPIO_CLK, ENABLE );	    // 打开 ADC IO端口时钟
		GPIO_InitStructure.GPIO_Pin = RAIN_AO_GPIO_PIN;			// 配置 ADC IO 引脚模式
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;		    // 设置为模拟输入
		
		GPIO_Init(RAIN_AO_GPIO_PORT, &GPIO_InitStructure);		// 初始化 ADC IO

		ADCx_Init();
	}
	#else
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		
		RCC_APB2PeriphClockCmd (RAIN_DO_GPIO_CLK, ENABLE );	    // 打开连接 传感器DO 的单片机引脚端口时钟
		GPIO_InitStructure.GPIO_Pin = RAIN_DO_GPIO_PIN;			// 配置连接 传感器DO 的单片机引脚模式
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;			// 设置为上拉输入
		
		GPIO_Init(RAIN_DO_GPIO_PORT, &GPIO_InitStructure);		// 初始化 
		
	}
	#endif
}

#if MODE
uint16_t RAIN_ADC_Read(void)
{
	//设置指定ADC的规则组通道，采样时间
	return ADC_GetValue(ADC_CHANNEL, ADC_SampleTime_55Cycles5);
}
#endif

uint16_t RAIN_GetData(void)
{
	#if MODE
	uint32_t tempData = 0;
	
	// 【修改点】移除了 delay_ms(5)，改为快速连续采样
	for (uint8_t i = 0; i < RAIN_READ_TIMES; i++)
	{
		tempData += RAIN_ADC_Read();
	}

	tempData /= RAIN_READ_TIMES;
	
    // 简单的限幅保护
    if(tempData > 4095) tempData = 4095;

	return 4095 - tempData; // 4095 - ADC值，使得水越多数值越大（或者是反逻辑，根据您之前的代码保持一致）
	
	#else
	uint16_t tempData;
	tempData = !GPIO_ReadInputDataBit(RAIN_DO_GPIO_PORT, RAIN_DO_GPIO_PIN);
	return tempData;
	#endif
}