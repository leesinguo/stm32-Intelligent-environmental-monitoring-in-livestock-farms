#include "mq2.h"

void MQ2_Init(void)
{
	#if MODE
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		RCC_APB2PeriphClockCmd (MQ2_AO_GPIO_CLK, ENABLE );
		GPIO_InitStructure.GPIO_Pin = MQ2_AO_GPIO_PIN;
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;
		GPIO_Init(MQ2_AO_GPIO_PORT, &GPIO_InitStructure);
		ADCx_Init(); // 确保 adcx.c 已包含
	}
	#else
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		RCC_APB2PeriphClockCmd (MQ2_DO_GPIO_CLK, ENABLE );
		GPIO_InitStructure.GPIO_Pin = MQ2_DO_GPIO_PIN;
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
		GPIO_Init(MQ2_DO_GPIO_PORT, &GPIO_InitStructure);
	}
	#endif
}

#if MODE
uint16_t MQ2_ADC_Read(void)
{
    // 【关键修改1】使用 MQ2 独有的通道宏
	uint16_t val = ADC_GetValue(MQ2_CHANNEL, ADC_SampleTime_55Cycles5);
    
    // 【关键修改2】软件修复左对齐问题
    // 如果读数大于 4095，说明是左对齐模式，强行右移4位
    if(val > 4095) {
        val = val >> 4;
    }
    return val;
}
#endif

uint16_t MQ2_GetData(void)
{
	#if MODE
	uint32_t  tempData = 0;
	for (uint8_t i = 0; i < MQ2_READ_TIMES; i++)
	{
		tempData += MQ2_ADC_Read();
		delay_ms(5);
	}
	tempData /= MQ2_READ_TIMES;
	return (uint16_t)tempData;
	#else
	uint16_t tempData;
	tempData = !GPIO_ReadInputDataBit(MQ2_DO_GPIO_PORT, MQ2_DO_GPIO_PIN);
	return tempData;
	#endif
}

float MQ2_GetData_PPM(void)
{
	#if MODE
	float  tempData = 0;
	for (uint8_t i = 0; i < MQ2_READ_TIMES; i++)
	{
		tempData += MQ2_ADC_Read(); // 这里会自动处理右移
		delay_ms(5);
	}
	tempData /= MQ2_READ_TIMES;
	
	// 这里的 tempData 现在是 0-4095 范围了，公式才不会出错
	float Vol = (tempData * 5.0f / 4096.0f); 
    
    // 保护：防止电压过高导致分母为0或负数
    if(Vol >= 4.9) Vol = 4.9; 
    if(Vol <= 0.1) Vol = 0.1;

	float RS = (5.0f - Vol) / (Vol * 0.5f); // 假设负载电阻是 0.5k? 通常模块是 1k 或 2k，请确认
	float R0 = 6.64;
	
	float ppm = pow(11.5428 * R0 / RS, 0.6549f);
	return ppm;
	#endif
}