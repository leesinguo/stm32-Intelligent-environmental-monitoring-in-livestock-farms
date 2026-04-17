#ifndef _DELAY_H_
#define _DELAY_H_




#include "stm32f10x.h"


void Delay_Init(void);

void delay_us(unsigned short us);

void DelayXms(unsigned short ms);

void delay_ms(unsigned short ms);

#endif
