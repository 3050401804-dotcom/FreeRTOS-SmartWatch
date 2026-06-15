#ifndef __LED_H
#define __LED_H 			   
#include "stm32f10x.h"
#include "SYS.h"
//LED灯定义
#define LED PBout(8)
#define BEEP1 PBout(9)
//#define IN2 PBout(10)
//#define IN1 PBout(11)
#define RELAY3 PBout(12)
#define RELAY2 PBout(13)  //排水
#define RELAY1 PBout(14)
#define BEEP PBout(15)
//#define motor1 PCout(10)
//#define motor2 PCout(11)

#define IN2 PCout(10)
#define IN1 PCout(11)
#define IN3 PCout(12)

void LED_init(void);

#endif





























