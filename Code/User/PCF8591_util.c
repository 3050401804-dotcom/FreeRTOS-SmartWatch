#include "PCF8591_util.h"

uint8_t RegistCmd = 0;
 
void PCF8591_SoftWareI2C_Init(void)//再次封装（声明其中一个即可）
{
	I2c_Init();
}
 
/*******************************************************************
DAC 变换, 转化函数               
*******************************************************************/
u8 DACconversion(unsigned char sla,unsigned char c,  unsigned char Val)
{
   Start_I2c();              //启动总线
   SendByte(sla);            //发送器件地址
   if(ack==0)return(0);
   SendByte(c);              //发送控制字节
   if(ack==0)return(0);
   SendByte(Val);            //发送DAC的数值  
   if(ack==0)return(0);
   Stop_I2c();               //结束总线
   return(1);
}

/*******************************************************************
ADC发送字节[命令]数据函数               
*******************************************************************/
u8 ISendByte(unsigned char sla,unsigned char c)
{
   Start_I2c();              //启动总线
   SendByte(sla);            //发送器件地址
   if(ack==0)return(0);      //应答信号
   SendByte(c);              //发送数据
   if(ack==0)return(0);
   Stop_I2c();               //结束总线
   return(1);
}

/*******************************************************************
ADC读字节数据函数               
*******************************************************************/
unsigned char IRcvByte(unsigned char sla)
{  unsigned char c;

   Start_I2c();          //启动总线
   SendByte(sla+1);      //发送器件地址，由于是读取，所以加1
   if(ack==0)return(0);
   c=RcvByte();          //读取数据0

   Ack_I2c(1);           //发送非就答位
   Stop_I2c();           //结束总线
   return(c);
}

uint8_t Get_ADCValue(uint8_t ch)
{
    uint8_t AdcValue = 0;
    ISendByte(0x90,0x40|ch);
	AdcValue=IRcvByte(0x90);

    return AdcValue;
}