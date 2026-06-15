#ifndef __KEY_H
#define __KEY_H 			   
#include "stm32f10x.h"
#include "SYS.h"
//KEY灯定义
#define KEY1 PBin(0)
#define KEY2 PBin(1)
#define KEY3 PBin(2)
#define KEY4 PBin(3)
#define KEY5 PBin(4)
#define KEY6 PBin(5)
#define KEY7 PCin(0)
void KEY_init(void);

#endif





























