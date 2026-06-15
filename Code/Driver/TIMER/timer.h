#ifndef __TIMER_H
#define __TIMER_H
#include <stm32f10x.h>
#include "stm32f10x_gpio.h"
#include "stm32f10x_tim.h"

void Tim1_Init(void);
void Tim2_Init(u16 arr,u16 psc);
#endif
