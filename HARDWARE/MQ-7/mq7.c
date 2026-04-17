#include "mq7.h"

void MQ7_Init(void)
{
	#if MODE
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		RCC_APB2PeriphClockCmd (MQ7_AO_GPIO_CLK, ENABLE );
		GPIO_InitStructure.GPIO_Pin = MQ7_AO_GPIO_PIN;
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AIN;
		GPIO_Init(MQ7_AO_GPIO_PORT, &GPIO_InitStructure);
		ADCx_Init();
	}
	#else
	{
		GPIO_InitTypeDef GPIO_InitStructure;
		RCC_APB2PeriphClockCmd (MQ7_DO_GPIO_CLK, ENABLE );
		GPIO_InitStructure.GPIO_Pin = MQ7_DO_GPIO_PIN;
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
		GPIO_Init(MQ7_DO_GPIO_PORT, &GPIO_InitStructure);
	}
	#endif
}

#if MODE
uint16_t MQ7_ADC_Read(void)
{
    // 【关键修改】使用 MQ7 专用通道 + 修复左对齐
	uint16_t val = ADC_GetValue(MQ7_CHANNEL, ADC_SampleTime_55Cycles5);
    if(val > 4095) val = val >> 4; // 修复异常大数值
    return val;
}
#endif

uint16_t MQ7_GetData(void)
{
	#if MODE
	uint32_t  tempData = 0;
	for (uint8_t i = 0; i < MQ7_READ_TIMES; i++)
	{
		tempData += MQ7_ADC_Read();
		delay_ms(5);
	}
	tempData /= MQ7_READ_TIMES;
	return (uint16_t)tempData;
	#else
	uint16_t tempData;
	tempData = !GPIO_ReadInputDataBit(MQ7_DO_GPIO_PORT, MQ7_DO_GPIO_PIN);
	return tempData;
	#endif
}

float MQ7_GetData_PPM(void)
{
	#if MODE
	float  tempData = 0;
	for (uint8_t i = 0; i < MQ7_READ_TIMES; i++)
	{
		tempData += MQ7_ADC_Read();
		delay_ms(5);
	}
	tempData /= MQ7_READ_TIMES;
	
	float Vol = (tempData * 5.0f / 4096.0f);
    
    // 保护
    if(Vol >= 4.9) Vol = 4.9;
    if(Vol <= 0.1) Vol = 0.1;

	float RS = (5.0f - Vol) / (Vol * 0.5f);
	float R0 = 6.64;
	
	float ppm = pow(11.5428 * R0 / RS, 0.6549f);
	return ppm;
	#endif
}