/********************************************************************************************************
*
*********************************************************************************************************/
#ifndef _18B20_H
#define _18B20_H

#include "stm32f10x.h"
#include "delay.h"

#define PORT_PIN_RCC    RCC_APB2Periph_GPIOB
#define B20_PORT        GPIOB
#define B20_PIN         GPIO_Pin_14


#define SET_DQ() 		GPIO_SetBits(B20_PORT,B20_PIN)
#define CLR_DQ() 		GPIO_ResetBits(B20_PORT,B20_PIN)

#define GET_DQ() 		GPIO_ReadInputDataBit(B20_PORT,B20_PIN)


void Onewire_Enable_GPIO_Port(void);
void Onewire_OUT_PULL_UP(void);
void Onewire_OUT_FLOATING(void);
void Onewire_IN_FLOATING(void);
void Onewire_IN_PULL_UP(void);
void _delay_us(u8 us);
void resetOnewire(void) ;
u8 rOnewire(void);
void wOnewire(u8 data);

void convertDs18b20(void);
float readTemp(void);

#endif /*_18B20_H*/

