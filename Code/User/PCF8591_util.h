/**
  ******************************************************************************
  * @file 	 PCF8591_util.h                                                                                         
  * @author	YQYUN                                                             
  * @version V1.0                                                                              
  * @date    2020-4-17                                                                       
  * @brief 	PCF8591（AD/DA）的读取工具,）			          
  ******************************************************************************
  */
#ifndef	_PCF8591_UTIL_H_
#define	_PCF8591_UTIL_H_

#include "IIC.h"

#define ADCHANNEL 0		//模拟输入通道0
#define PCF_READ_ADRESS 	0x91	//PCF8591的读地址
#define PCF_WRITE_ADRESS 	0x90	//PCF8591的写地址



 /**
  * @brief  读取一次当前的ADC转换值 
  * @param  void
  * @retval void
  */
void PCF8591_SoftWareI2C_Init(void);//再次封装（声明其中一个即可）
uint8_t Get_ADCValue(uint8_t ch);
#endif
