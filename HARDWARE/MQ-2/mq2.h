#ifndef __MQ2_H
#define	__MQ2_H
#include "stm32f10x.h"
#include "adcx.h"
#include "delay.h"
#include "math.h"

#define MQ2_READ_TIMES	10  //MQ-2传感器ADC循环读取次数
#define	MODE 	1           //模拟AO: 1

// MQ-2 GPIO宏定义
#if MODE
    #define		MQ2_AO_GPIO_CLK			RCC_APB2Periph_GPIOA
    #define 	MQ2_AO_GPIO_PORT		GPIOA
    #define 	MQ2_AO_GPIO_PIN			GPIO_Pin_4
    // 【关键修改】改名，防止和其他传感器冲突
    #define     MQ2_CHANNEL             ADC_Channel_4 
#else
    #define		MQ2_DO_GPIO_CLK			RCC_APB2Periph_GPIOA
    #define 	MQ2_DO_GPIO_PORT		GPIOA
    #define 	MQ2_DO_GPIO_PIN			GPIO_Pin_1			
#endif

void MQ2_Init(void);
uint16_t MQ2_GetData(void);
float MQ2_GetData_PPM(void);

#endif /* __MQ2_H */