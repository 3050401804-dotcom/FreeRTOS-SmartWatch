#include "timer.h"
//TIM1  PWM产生定时器
void Tim1_Init(void)
{
	// 定义1个结构体变量
	TIM_TimeBaseInitTypeDef  TIM_TimeBaseStructure;
	TIM_OCInitTypeDef  TIM_OCInitStructure;	
	GPIO_InitTypeDef GPIO_InitStructure;        
	
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA|RCC_APB2Periph_GPIOB|RCC_APB2Periph_AFIO, ENABLE);        // 打开GPIOX时钟	
	RCC_APB2PeriphClockCmd( RCC_APB2Periph_TIM1 , ENABLE);        // 打开TIM1时钟
	TIM_DeInit(TIM1); //重设为缺省值 

	/*PWM初始化: TIM1 channel 1 as alternate function push-pull */     
//	GPIO_InitStructure.GPIO_Pin =  GPIO_Pin_13 ;
//	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;         // 复用推挽输出
//	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
//	GPIO_Init(GPIOB, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin =  GPIO_Pin_8 ;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;         // 复用推挽输出
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(GPIOA, &GPIO_InitStructure);		

	
	/*TIM1时钟配置*/ 
	TIM_TimeBaseStructure.TIM_Prescaler = SystemCoreClock/10000-1;       //预分频(时钟分频) 
	TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;   //向上计数 
	TIM_TimeBaseStructure.TIM_Period =100-1;//装载值    
	TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;    //设置了时钟分割  
	TIM_TimeBaseStructure.TIM_RepetitionCounter = 0x0;     //周期计数器值   
	TIM_TimeBaseInit(TIM1,&TIM_TimeBaseStructure);     //初始化TIMx的时间基数单位 
								  
	/* Channel 1 Configuration in PWM mode 通道一的PWM */ 
	TIM_OCInitStructure.TIM_OCMode =TIM_OCMode_PWM2;       //PWM 模式2 
	TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable; //正向通道有效 PA8 
	TIM_OCInitStructure.TIM_OutputNState = TIM_OutputNState_Disable; //反向通道也有效 PB13 
	TIM_OCInitStructure.TIM_Pulse = 0;          //占空时间 ，互补的输出正好相反 
	TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_Low; //输出极性 
	TIM_OCInitStructure.TIM_OCNPolarity = TIM_OCNPolarity_Low;     //互补端的极性 
	TIM_OCInitStructure.TIM_OCIdleState = TIM_OCIdleState_Reset;   
	TIM_OCInitStructure.TIM_OCNIdleState = TIM_OCIdleState_Reset; 
	TIM_OC1Init(TIM1,&TIM_OCInitStructure);        //数初始化外设TIMx通道1
	 
	/* TIM1 counter enable开定时器 */ 
	TIM_Cmd(TIM1,ENABLE); 
	 
	/* TIM1 Main Output Enable 使能 TIM1外设的主输出*/ 
	TIM_CtrlPWMOutputs(TIM1,ENABLE); 
} 


//通用定时器2中断初始化
//这里时钟选择为APB1的2倍，而APB1为36M
//arr：自动重装值。
//psc：时钟预分频数
//这里使用的是定时器2!
void Tim2_Init(u16 arr,u16 psc)
{
	GPIO_InitTypeDef GPIO_InitStructure;
    TIM_TimeBaseInitTypeDef  TIM_TimeBaseStructure;
	TIM_ICInitTypeDef TIM_ICInitStructure;
	NVIC_InitTypeDef NVIC_InitStructure;

	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA|RCC_APB2Periph_AFIO,ENABLE);	 //使能PA端口时钟和复用时钟
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE); //时钟使能
	
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1; //端口配置
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD; //下拉输入
	GPIO_Init(GPIOA, &GPIO_InitStructure);					     //根据设定参数初始化GPIOA
	
	//定时器TIM2初始化
	TIM_TimeBaseStructure.TIM_Period = arr; //设置在下一个更新事件装入活动的自动重装载寄存器周期的值	
	TIM_TimeBaseStructure.TIM_Prescaler =psc; //设置用来作为TIMx时钟频率除数的预分频值
	TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1; //设置时钟分割:TDTS = Tck_tim
	TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;  //TIM向上计数模式
	TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure); //根据指定的参数初始化TIMx的时间基数单位
 
	
//	TIM_ICInitStructure.TIM_Channel = TIM_Channel_2;
//	TIM_ICInitStructure.TIM_ICPolarity = TIM_ICPolarity_Rising;	//上升沿捕获
//	TIM_ICInitStructure.TIM_ICSelection = TIM_ICSelection_DirectTI; //映射到TI1上
//	TIM_ICInitStructure.TIM_ICPrescaler = TIM_ICPSC_DIV1;	 //配置输入分频,不分频 
//	TIM_ICInitStructure.TIM_ICFilter = 0x00;//IC1F=0000 配置输入滤波器 不滤波
//	TIM_ICInit(TIM2,&TIM_ICInitStructure);	
//	//使能中断允许位  DIER .BIT0
//	TIM_ITConfig(TIM2,TIM_IT_CC2,ENABLE);
	TIM_ITConfig(TIM2,TIM_IT_Update,ENABLE);

	//中断优先级NVIC设置
	NVIC_InitStructure.NVIC_IRQChannel = TIM2_IRQn;  //TIM2中断
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;  //先占优先级0级
	NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;  //从优先级3级
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE; //IRQ通道被使能
	NVIC_Init(&NVIC_InitStructure);  //初始化NVIC寄存器


	TIM_Cmd(TIM2, ENABLE);  //使能TIM2				 
}


//u16 SPEED= 0;
////定时器2中断服务程序
//void TIM2_IRQHandler(void)   //TIM2中断
//{
//	static u16 count= 0;//捕获变量
//	if(TIM_GetITStatus(TIM2,TIM_IT_CC2))//捕获
//	{
//		TIM_ClearITPendingBit(TIM2,TIM_IT_CC2);
//		SPEED++;
//		
//	}
//	if(TIM_GetITStatus(TIM2,TIM_IT_Update))//更新中断
//	{
//		TIM_ClearITPendingBit(TIM2,TIM_IT_Update);
//	}
//}












