#ifndef __MQ7_H
#define	__MQ7_H
#include "stm32f10x.h"
#include "adcx.h"
#include "delay.h"
#include "math.h"

#define MQ7_READ_TIMES	10
#define	MODE 	1

// MQ-7 GPIO宏定义
#if MODE
    #define		MQ7_AO_GPIO_CLK			RCC_APB2Periph_GPIOA
    #define 	MQ7_AO_GPIO_PORT		GPIOA
    #define 	MQ7_AO_GPIO_PIN			GPIO_Pin_1
    // 【关键修改】改名
    #define     MQ7_CHANNEL             ADC_Channel_1
#else
    #define		MQ7_DO_GPIO_CLK			RCC_APB2Periph_GPIOA
    #define 	MQ7_DO_GPIO_PORT		GPIOA
    #define 	MQ7_DO_GPIO_PIN			GPIO_Pin_1			
#endif

void MQ7_Init(void);
uint16_t MQ7_GetData(void);
float MQ7_GetData_PPM(void);

#endif /* __MQ7_H */