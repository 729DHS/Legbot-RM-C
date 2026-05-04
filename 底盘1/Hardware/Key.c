#include "stm32f4xx.h"                  // Device header
#include "stm32f4xx_conf.h"
#include "Delay.h"

/*
 *函数简介:按键初始化
 *参数说明:无
 *返回类型:无
 *备注:默认引脚PA0,按下为低电平
 */
void Key_Init(void)
{
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA,ENABLE);//开启时钟
	
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_IN;
	GPIO_InitStructure.GPIO_PuPd=GPIO_PuPd_UP;//上拉输入
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_0;
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_100MHz;
	GPIO_Init(GPIOA,&GPIO_InitStructure);
}

/*
 *函数简介:按键函数
 *参数说明:无
 *返回类型:无
 *备注:按下低电平
 */
void Key(void)
{
	if(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_0)==0)//判断按下按键
	{
		Delay_ms(20);//消抖
		while(GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_0)==0);//判断松开
		Delay_ms(20);//消抖
	}
}

/*
 *函数简介:按键外部中断初始化
 *参数说明:无
 *返回类型:无
 *备注:默认引脚PA0,按下为低电平
 *备注:默认外部中断上升沿触发
 */
void Key_InterruptInit(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG,ENABLE);
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA,ENABLE);//开启时钟
	
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_IN;
	GPIO_InitStructure.GPIO_PuPd=GPIO_PuPd_UP;//上拉输入
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_0;
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOA,&GPIO_InitStructure);
	
	SYSCFG_EXTILineConfig(EXTI_PortSourceGPIOA,EXTI_PinSource0);//配置PA0与中断线的映射关系
	
	EXTI_InitTypeDef EXTI_InitStructure;
	EXTI_InitStructure.EXTI_Line=EXTI_Line0;//配置中断线0
	EXTI_InitStructure.EXTI_LineCmd=ENABLE;//使能中断线
	EXTI_InitStructure.EXTI_Mode=EXTI_Mode_Interrupt;//配置为外部中断模式
	EXTI_InitStructure.EXTI_Trigger=EXTI_Trigger_Rising;//选择上升沿触发
	EXTI_Init(&EXTI_InitStructure);//初始化EXTI
	
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);//选择NVIC分组为2
	
	NVIC_InitTypeDef NVIC_InitStructure;
	NVIC_InitStructure.NVIC_IRQChannel=EXTI0_IRQn;//配置NVIC通道0
	NVIC_InitStructure.NVIC_IRQChannelCmd=ENABLE;//使能NVIC通道
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=1;//抢占优先级
	NVIC_InitStructure.NVIC_IRQChannelSubPriority=1;//响应优先级
	NVIC_Init(&NVIC_InitStructure);//初始化NVIC
}

/*
 *函数简介:按键外部中断中断函数
 *参数说明:无
 *返回类型:无
 *备注:无
 */
//void EXTI0_IRQHandler(void)
//{
//	if(EXTI_GetITStatus(EXTI_Line0)==SET)//检测按键外部中断触发(即检测EXTI通道0中断触发)
//	{
//		EXTI_ClearITPendingBit(EXTI_Line0);//清除标志位
//		//函数体
//	}
//}

/*
 *函数简介:按键定时器扫描初始化
 *参数说明:无
 *返回类型:无
 *备注:默认定时20ms
 */
void Key_TIMScanInit(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM9,ENABLE);
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA,ENABLE);//开启时钟
	
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_IN;
	GPIO_InitStructure.GPIO_PuPd=GPIO_PuPd_UP;//上拉输入
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_0;
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_50MHz;
	GPIO_Init(GPIOA,&GPIO_InitStructure);
	
	TIM_InternalClockConfig(TIM9);//选择时基单元的时钟

	TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure;//配置时基单元（配置参数）
	TIM_TimeBaseInitStructure.TIM_ClockDivision=TIM_CKD_DIV1;//配置时钟分频为1分频
	TIM_TimeBaseInitStructure.TIM_CounterMode=TIM_CounterMode_Up;//配置计数器模式为向上计数
	TIM_TimeBaseInitStructure.TIM_Period=1680-1;//配置自动重装值ARR
	TIM_TimeBaseInitStructure.TIM_Prescaler=2000-1;//配置分频值PSC,默认频率50Hz
	TIM_TimeBaseInitStructure.TIM_RepetitionCounter=0;//配置重复计数单元的置为0
	TIM_TimeBaseInit(TIM9,&TIM_TimeBaseInitStructure);//初始化TIM9
	
	TIM_ClearFlag(TIM9,TIM_FLAG_Update);//清除配置时基单元产生的中断标志位
	
	TIM_ITConfig(TIM9,TIM_IT_Update,ENABLE);//使能更新中断
	
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);//选择NVIC分组
	
	NVIC_InitTypeDef NVIC_InitStructure;//配置NVIC（配置参数）
	NVIC_InitStructure.NVIC_IRQChannel=TIM1_BRK_TIM9_IRQn;//选择中断通道为TIM9
	NVIC_InitStructure.NVIC_IRQChannelCmd=ENABLE;//使能中断通道
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=1;//抢占优先级
	NVIC_InitStructure.NVIC_IRQChannelSubPriority=1;//响应优先级
	NVIC_Init(&NVIC_InitStructure);//初始化NVIC
	
	TIM_Cmd(TIM9,ENABLE);//启动定时器
}

/*
 *函数简介:TIM9定时器更新中断函数
 *参数说明:无
 *返回类型:无
*备注:20ms扫描一次,默认检测上升沿
 */
//void TIM1_BRK_TIM9_IRQHandler(void)
//{
//	if(TIM_GetITStatus(TIM9,TIM_IT_Update)==SET)//检测TIM9更新
//	{
//		TIM_ClearITPendingBit(TIM9,TIM_IT_Update);//清除标志位
//		static uint8_t Key_LastStatus=1,Key_NowStatus=1;//获取此次按键电平和上一次电平
//		Key_LastStatus=Key_NowStatus;
//		Key_NowStatus=GPIO_ReadInputDataBit(GPIOA,GPIO_Pin_0);
//		if(Key_LastStatus==0 && Key_NowStatus==1)//判断为上升沿,即按键按下
//		{
//			//函数体
//		}
//	}
//}
