#include "DHT11.h"
#include "delay.h"

DHT11_TypeDef DHT11;					      	//全局变量

void Delay_u(uint16_t time)
{
    uint16_t i=0;
    i=1*time;
    while(i--);
}
	//DHT11的IO初始化
void DHT_OUTPUT_PP(void)
{
	GPIO_InitTypeDef  GPIO_InitStructure;
	RCC_APB2PeriphClockCmd(RCC_AHBxPeriph_DHT, ENABLE);	
	GPIO_InitStructure.GPIO_Pin   = DHT_GPIO_PIN;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(DHT_GPIO, &GPIO_InitStructure); //初始化GPIO
}
void DHT_INPUT(void)
{
	GPIO_InitTypeDef  GPIO_InitStructure;
	RCC_APB2PeriphClockCmd(RCC_AHBxPeriph_DHT, ENABLE);	//使能端口时钟
	GPIO_InitStructure.GPIO_Pin   = DHT_GPIO_PIN;
	GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPU;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(DHT_GPIO, &GPIO_InitStructure); //初始化GPIO	
}

//DHT11初始化
void DHT11_Init(void)
{
		DHT_OUTPUT_PP();
	 	DHT11.Tem_H = 0;
		DHT11.Tem_L = 0;
		DHT11.Hum_H = 0;
		DHT11.Hum_L = 0; 		
}

//读取温湿度一个字节
int DH11_ReadByte(void)
{
	int data=0;
	char i;
	char cout;
	
	for(i=0; i<8; i++)
	{
		//读取50us的低电平
		cout=1;
		while((!DHT_READ_IO )&& cout++);
		//延时30us之后读取IO口的状态
		Delay_u(24);
		//先把上次的数据移位，再保存本次的数据位
		data = data << 1;
		
		if(DHT_READ_IO==1)
		{	
			data |= 1;
		}		
		//等待输入的是低电平，进入下一位数据接收
		cout=1;
		while(DHT_READ_IO && cout++);
	}

	return data;
}
//读取温湿度
int DHT11_ReadData(void)
{
	unsigned int cout = 1;
	unsigned int T_H, T_L, H_H, H_L, Check;

	//设置为IO口输出模式
	DHT_OUTPUT_PP();
	DHT_WRITE_IO=1;
	//MCU开始起始信号
	DHT_WRITE_IO=0;
	delay_ms(20);		//拉低至少18ms
	DHT_WRITE_IO=1;		
	//设置为IO口输入模式
	DHT_INPUT();
	cout=1;
	while(DHT_READ_IO && cout++);//检测应答信号
	//读取DH11响应
	if(DHT_READ_IO == 0)
	{
		//等待80us的高电平
		cout = 1;
		while((!DHT_READ_IO )&& cout++);
		//等待80us的低电平
		cout = 1;
		while(DHT_READ_IO && cout++);
		//读取8bit的湿度整数数据
		H_H = DH11_ReadByte();
		//读取8bit的湿度小数数据
		H_L = DH11_ReadByte();
		//读取8bit的温度整数数据
		T_H = DH11_ReadByte();
		//读取8bit的温度小数数据
		T_L = DH11_ReadByte();
		//读取8bit的校验和
		Check = DH11_ReadByte();
		if(Check == (H_H + H_L + T_H + T_L))
		{
			DHT11.Hum_H = H_H;
			DHT11.Hum_L = H_L;
			DHT11.Tem_H = T_H;
			DHT11.Tem_L = T_L;	
			
			return 1;
		}
		else
			return 0;
	}
	return 0;
}

