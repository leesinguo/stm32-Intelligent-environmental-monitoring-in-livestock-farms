#include "stm32f10x.h"
#include "esp8266.h"
#include "delay.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>

#define ESP8266_WIFI_INFO		"AT+CWJAP=\"00\",\"88888888\"\r\n"

unsigned char esp8266_buf[512];
unsigned short esp8266_cnt = 0, esp8266_cntPre = 0;

void ESP8266_Clear(void)
{
	memset(esp8266_buf, 0, sizeof(esp8266_buf));
	esp8266_cnt = 0;
}

_Bool ESP8266_WaitRecive(void)
{
	if(esp8266_cnt == 0) return REV_WAIT;
	if(esp8266_cnt == esp8266_cntPre) {
		esp8266_cnt = 0;
		return REV_OK;
	}
	esp8266_cntPre = esp8266_cnt;
	return REV_WAIT;
}

_Bool ESP8266_SendCmd(char *cmd, char *res)
{
	unsigned char timeOut = 200;
	Usart_SendString(USART2, (unsigned char *)cmd, strlen((const char *)cmd));
	while(timeOut--) {
		if(ESP8266_WaitRecive() == REV_OK) {
			if(strstr((const char *)esp8266_buf, res) != NULL) {
				ESP8266_Clear();
				return 0;
			}
		}
		delay_ms(10);
	}
	return 1;
}

void ESP8266_SendData(unsigned char *data, unsigned short len)
{
	char cmdBuf[32];
	ESP8266_Clear();
	sprintf(cmdBuf, "AT+CIPSEND=%d\r\n", len);
	if(!ESP8266_SendCmd(cmdBuf, ">")) {
		Usart_SendString(USART2, data, len);
	}
}

// 【重要修复】这里必须用 for 循环，绝对不能用 do-while(timeOut--)
unsigned char *ESP8266_GetIPD(unsigned short timeOut)
{
	char *ptrIPD = NULL;
	
	// 如果 timeOut 是 0，循环也会安全退出，不会卡死 65535 次
	for(int i = 0; i <= timeOut; i++)
	{
		if(ESP8266_WaitRecive() == REV_OK)
		{
			ptrIPD = strstr((char *)esp8266_buf, "IPD,");
			if(ptrIPD != NULL)
			{
				ptrIPD = strchr(ptrIPD, ':');
				if(ptrIPD != NULL)
				{
					ptrIPD++;
					return (unsigned char *)(ptrIPD);
				}
			}
		}
		// 只有当 timeOut 大于 0 时才延时，防止传入 0 时卡顿
		if(timeOut > 0 && i < timeOut) delay_ms(5);
	}
	return NULL;
}

void ESP8266_Init(void)
{
	ESP8266_Clear();
	UsartPrintf(USART_DEBUG, "1. AT\r\n");
	while(ESP8266_SendCmd("AT\r\n", "OK")) delay_ms(500);
	UsartPrintf(USART_DEBUG, "2. CWMODE\r\n");
	while(ESP8266_SendCmd("AT+CWMODE=1\r\n", "OK")) delay_ms(500);
	UsartPrintf(USART_DEBUG, "3. AT+CWDHCP\r\n");
	while(ESP8266_SendCmd("AT+CWDHCP=1,1\r\n", "OK")) delay_ms(500);
	UsartPrintf(USART_DEBUG, "4. CWJAP\r\n");
	while(ESP8266_SendCmd(ESP8266_WIFI_INFO, "GOT IP")) delay_ms(500);
	UsartPrintf(USART_DEBUG, "5. ESP8266 Init OK\r\n");
}

void USART2_IRQHandler(void)
{
	if(USART_GetITStatus(USART2, USART_IT_RXNE) != RESET)
	{
		if(esp8266_cnt >= sizeof(esp8266_buf)) esp8266_cnt = 0;
		esp8266_buf[esp8266_cnt++] = USART2->DR;
		USART_ClearFlag(USART2, USART_FLAG_RXNE);
	}
}