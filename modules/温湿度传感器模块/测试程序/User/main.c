//////////////////////////////////////////////////////////////////////////////////	 
//本程序只供学习使用，未经作者许可，不得用于其它任何用途
//欣薇电子
//
//  版 本 号   : v1.0
//  作    者   : 欣薇电子
//  生成日期   : 20241125
//  最近修改   : 
//  功能描述   :串口输出温湿度值
// 日    期   : 
// 作    者   : 欣薇电子
// 修改内容   : 创建文件
//版权所有，盗版必究。
//Copyright(C) 欣薇电子2024/11/25
//All rights reserved
//******************************************************************************/

#include "sys.h"
#include "Delay.h" 
#include "usart1.h"
#include "usart.h"
#include "LED.h"
#include "DHT11.h"
#include <stdio.h>
uint8_t humidity;									//湿度
uint8_t temp;											//温度
char display_buf[48] = {0};		 		//类型转换


int main(void)
{
	uint8_t dht_status;

	Delay_Init();										//延时初始化
	Usart1_Init(9600);							//串口波特率设置为9600
	USART1_SendString("\r\nUSART1 OK\r\n");
	USART1_SendString("DHT11 PIN PA1\r\n");
	Delay_ms(1200);								// DHT11 power-on settle
	dht_status = DHT11_Init();					//温湿度初始化
	if (dht_status == 0)
	{
		USART1_SendString("DHT11 OK\r\n");
	}
	else
	{
		USART1_SendString("DHT11 ERR\r\n");
	}
	Delay_ms(400);									//延时
//	Led_Init();											//LED初始化
	
	while(1)
	{
		dht_status = DHT11_Read_Data(&temp,&humidity);	  //读取温湿度值
		if (dht_status == 0)
		{
			sprintf(display_buf, "H:%d%% T:%dC\r\n", humidity, temp);
		}
		else
		{
			sprintf(display_buf, "DHT11 read err\r\n");
		}
		USART1_SendString(display_buf);
		Delay_ms(1000);
//		Delay_ms(500);
//		GPIO_SetBits(LEDS_GPIO_PORT,LEDS_GPIO_PIN);
//		Delay_ms(500);
//		GPIO_ResetBits(LEDS_GPIO_PORT,LEDS_GPIO_PIN);
//		Delay_ms(500);
	}
}

