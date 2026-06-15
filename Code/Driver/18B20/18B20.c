#include "18B20.h"
void Delay_ms(uint16_t time)
{
    while(time--);
}
//是能PA口时钟
void Onewire_Enable_GPIO_Port(void)
{
  RCC_APB2PeriphClockCmd(PORT_PIN_RCC,ENABLE);
}
//单独对温度引脚设置推挽输出
void Onewire_OUT_PULL_UP(void)
{
	GPIO_InitTypeDef GPIO_InitStruct;
	GPIO_InitStruct.GPIO_Pin = B20_PIN;
	GPIO_InitStruct.GPIO_Mode = GPIO_Mode_Out_PP;
	GPIO_InitStruct.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(B20_PORT, &GPIO_InitStruct);
}
//单独对温度引进设置浮空输入
void Onewire_IN_FLOATING(void)
{
	GPIO_InitTypeDef GPIO_InitStruct;
	GPIO_InitStruct.GPIO_Pin = B20_PIN;
	GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IN_FLOATING;
	GPIO_InitStruct.GPIO_Speed = GPIO_Speed_10MHz;
	GPIO_Init(B20_PORT, &GPIO_InitStruct);
}
//单独对温度引进设置上拉输入
void Onewire_IN_PULL_UP(void)
{

	GPIO_InitTypeDef GPIO_InitStruct;
	GPIO_InitStruct.GPIO_Pin = B20_PIN;
	GPIO_InitStruct.GPIO_Mode = GPIO_Mode_IPU;
	GPIO_InitStruct.GPIO_Speed = GPIO_Speed_10MHz;
	GPIO_Init(B20_PORT, &GPIO_InitStruct);
	
}


/* 根据厂家芯片手册要求复位温度传感器 */
void resetOnewire(void) 
{
	int count;
	Onewire_OUT_PULL_UP();
	CLR_DQ();
	Delay_ms(480);//480---960US
	SET_DQ();
	Delay_ms(15);//15-60us
	Onewire_IN_PULL_UP(); 
	while((GET_DQ()));//等待应答
	Delay_ms(10);//延时小于240us即可
	count=0;
	while(!(GET_DQ())){count++;if(count>1000)break;};//应该结束
	Onewire_OUT_PULL_UP();
	SET_DQ();
}

/* 读取8位温度数据 */
u8 rOnewire(void)
{
   u8 data=0,i=0;
    for(i=0;i<8;i++)
    {
			Onewire_OUT_PULL_UP();
			CLR_DQ();
			data=data>>1;
			SET_DQ();
			Onewire_IN_PULL_UP();
			Delay_ms(10);//读取DS182015us后信号
			if(GET_DQ())data|=0x80;
			Onewire_OUT_PULL_UP();
			SET_DQ();
			Delay_ms(60);
    }
    return(data);
}

/* 写8位温度数据 */
void wOnewire(u8 data)
{
	u8 i=0;
	Onewire_OUT_PULL_UP();
	SET_DQ();
	Delay_ms(15);
    	for(i=0;i<8;i++)
    	{
		CLR_DQ();
		if(data&0x01)
		{
			SET_DQ();
		}
   	 	else
   	 	{
			CLR_DQ();
		}
		data=data>>1;
		Delay_ms(60);  //60
		SET_DQ();
		Delay_ms(3);
    }
}

//温度转换函命令写入
void convertDs18b20(void) 
{ 
	Onewire_Enable_GPIO_Port();//开启时钟
    resetOnewire(); 
    wOnewire(0xcc); 
    wOnewire(0x44); 
}
//读取温度
float readTemp(void) 
{ 
	char temph,templ,temp;
	int retemp;
	float retemp1;
	//转换温度
	convertDs18b20();//开始转换温度
	//复位后，开始读取温度
	resetOnewire(); 
	wOnewire(0xcc); 
	wOnewire(0xbe); 
	//读取温度低8位，高8位	
	templ=rOnewire(); 
	temph=rOnewire(); 
	//计算温度值
    if(temph>7)
    {
        temph=~temph;
        templ=~templ; 
        temp=0;					//温度为负  
    }else temp=1;				//温度为正	  	  
    retemp=temph; 					//获得高八位
    retemp<<=8;    
    retemp+=templ;					//获得低八位
    retemp1=(float)retemp*0.0625;		//转换  
	
	if(temp)return retemp1; 		//返回温度值
	else return -retemp1;  

}

