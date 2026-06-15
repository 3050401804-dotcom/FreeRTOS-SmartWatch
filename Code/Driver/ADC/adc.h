#ifndef __ADC_H
#define __ADC_H	
#include <stm32f10x.h>
#include "delay.h"
void DMA_Adc_Init(void);
void ADC1_Init(void);
uint16_t Read_Adc1(uint8_t ch);
#endif 
