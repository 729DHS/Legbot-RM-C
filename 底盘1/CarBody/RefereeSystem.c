#include "stm32f4xx.h"                  // Device header
#include "stm32f4xx_conf.h"
#include "RefereeSystem_CRCTable.h"

/****************************************************************************************************

	此处裁判系统只接收0x0201命令,获取机器人性能体系数据,主要获取发射机构是否上电
	帧格式:
		0xA5	0x0D	0x00	包序号	帧头CRC8校验	0x01	0x02	13ByteData	整包CRC16校验
		 |___________________________________|			 |_______|			 |
						 帧头							  命令码			数据
	
****************************************************************************************************/

uint8_t RefereeSystem_RxData;//裁判系统接收数据
uint8_t RefereeSystem_RxHEXPacket[22]={0xA5,0x0D,0x00,0x00,0x00,0x01,0x02,0};//裁判系统接收数据缓冲区
uint8_t RefereeSystem_RxHEXPacket2[25]={0xA5,0x10,0x00,0x00,0x00,0x02,0x02,0};//裁判系统接收数据缓冲区
uint8_t RefereeSystem_ShooterStatus;//发射机构状态,0-发射机构未上电,1-发射机构上电
uint16_t RefereeSystem_Buffer;//发射机构状态,0-发射机构未上电,1-发射机构上电
float RefereeSystem_Power;//发射机构状态,0-发射机构未上电,1-发射机构上电
int RefereeSystem_PowerRow;
uint16_t RefereeSystem_Ref;//发射机构状态,0-发射机构未上电,1-发射机构上电

/*
 *函数简介:裁判系统CRC8查表计算
 *参数说明:校验数据
 *参数说明:数据长度
 *参数说明:CRC初始值(默认给参数0xFF)
 *返回类型:无
 *备注:表格位于Referee System_CRCTable.h文件中CRC8_Table数组
 */
uint8_t RefereeSystem_GetCRC8CheckSum(uint8_t *Data,uint16_t Length,uint8_t Initial) 
{ 
	uint8_t Minuend;
	while(Length--)
	{
		Minuend=Initial^(*Data);
		Data++;
		Initial=CRC8_Table[Minuend];
	}
	return Initial;
}

/*
 *函数简介:裁判系统CRC8校验
 *参数说明:校验数据(含尾端CRC校验码)
 *参数说明:数据长度
 *返回类型:校验正确返回1,否则返回0
 *备注:无
 */
uint8_t RefereeSystem_VerifyCRC8CheckSum(uint8_t *Data,uint16_t Length) 
{ 
	uint8_t CRC8CheckSum=0;
	if((Data==0) || (Length<=2))return 0;//特殊情况处理
	CRC8CheckSum=RefereeSystem_GetCRC8CheckSum(Data,Length-1,CRC8_Initial);//获取CRC8计算值
	return CRC8CheckSum==Data[Length-1];//测量值与计算值相比较
} 

/*
 *函数简介:裁判系统CRC16查表计算
 *参数说明:校验数据
 *参数说明:数据长度
 *参数说明:CRC初始值(默认给参数0xFFFF)
 *返回类型:无
 *备注:表格位于Referee System_CRCTable.h文件中CRC16_Table数组
 */
uint16_t RefereeSystem_GetCRC16CheckSum(uint8_t *Data,uint32_t Length,uint16_t Initial)
{ 
	uint8_t Minuend;
	while(Length--)
	{
		Minuend=*Data;
		Data++;
		Initial=((uint16_t)(Initial)>>8)^CRC16_Table[((uint16_t)(Initial)^(uint16_t)(Minuend))&0x00FF];
	}
	return Initial;
}

/*
 *函数简介:裁判系统CRC16校验
 *参数说明:校验数据(含尾端CRC校验码)
 *参数说明:数据长度
 *返回类型:校验正确返回1,否则返回0
 *备注:无
 */
uint32_t RefereeSystem_VerifyCRC16CheckSum(uint8_t *Data, uint32_t Length) 
{ 
	uint16_t CRC16CheckSum=0; 
	if((Data==0)||(Length<=2))return 0;//特殊情况处理 
	CRC16CheckSum=RefereeSystem_GetCRC16CheckSum(Data,Length-2,CRC16_Initial);//获取CRC16计算值
	return ((CRC16CheckSum&0xFF)==Data[Length-2]&&((CRC16CheckSum>>8)&0xff)==Data[Length-1]);//测量值与计算值相比较
}

/*
 *函数简介:裁判系统接收初始化
 *参数说明:无
 *返回类型:无
 *备注:默认使用UART1(USART6),默认Rx引脚PG9
 */
void RefereeSystem_ReceiveInit(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART6,ENABLE);
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOG,ENABLE);//开启时钟

	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Mode=GPIO_Mode_AF;
	GPIO_InitStructure.GPIO_OType=GPIO_OType_PP;//复用推挽
	GPIO_InitStructure.GPIO_PuPd=GPIO_PuPd_UP;//默认上拉
	GPIO_InitStructure.GPIO_Pin=GPIO_Pin_9;
	GPIO_InitStructure.GPIO_Speed=GPIO_Speed_100MHz;
	GPIO_Init(GPIOG,&GPIO_InitStructure);//初始化UART1-Rx(PG9)
	
	GPIO_PinAFConfig(GPIOG,GPIO_PinSource9,GPIO_AF_USART6);//开启PG9的USART6复用模式
	
	USART_InitTypeDef USART_InitStructure;
	USART_InitStructure.USART_BaudRate=115200;//配置波特率115200
	USART_InitStructure.USART_HardwareFlowControl=USART_HardwareFlowControl_None;//配置无硬件流控制
	USART_InitStructure.USART_Mode=USART_Mode_Rx;//配置为接收模式
	USART_InitStructure.USART_Parity=USART_Parity_No;//配置为无校验位
	USART_InitStructure.USART_StopBits=USART_StopBits_1;//配置停止位为1
	USART_InitStructure.USART_WordLength=USART_WordLength_8b;//配置字长8bit
	USART_Init(USART6,&USART_InitStructure);//初始化USART6
	
	USART_ITConfig(USART6,USART_IT_RXNE,ENABLE);//打通USART6到NVIC的串口接收中断通道
	
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);//选择NVIC分组2(2位抢占优先级，2位响应优先级)
	
	NVIC_InitTypeDef NVIC_InitStructure;
	NVIC_InitStructure.NVIC_IRQChannel=USART6_IRQn;//选择USART6中断通道
	NVIC_InitStructure.NVIC_IRQChannelCmd=ENABLE;//使能中断通道
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=1;//抢占优先级为1
	NVIC_InitStructure.NVIC_IRQChannelSubPriority=1;//响应优先级为1
	NVIC_Init(&NVIC_InitStructure);//初始化USART6的NVIC
	
	USART_Cmd(USART6,ENABLE);//启动USART6
}

/*
 *函数简介:UART1串口中断接收裁判系统数据
 *参数说明:无
 *返回类型:无
 *备注:数据帧格式在最上方注释
 */
void USART6_IRQHandler(void)
{
	#define DataLength		15//有效数据位数
	#define DataLength2		18//有效数据位数
	
	static int RxHEXState=0;//定义静态变量用于接收模式的选择
	static int pRxHEXState=0;//定义静态变量用于充当计数器
	
	if(USART_GetITStatus(USART6,USART_IT_RXNE)==SET)//查询接收中断标志位
	{
		USART_ClearITPendingBit(USART6,USART_IT_RXNE);//清除接收中断标志位
		
		RefereeSystem_RxData=USART_ReceiveData(USART6);//将数据存入缓存区
		
		if(RxHEXState==0){if(RefereeSystem_RxData==0xA5)RxHEXState=1;}//接收帧头并CRC校验
		else if(RxHEXState==1){if(RefereeSystem_RxData==0x0D)RxHEXState=2;else if(RefereeSystem_RxData==0x10)RxHEXState=8;else RxHEXState=1;}
		else if(RxHEXState==2){if(RefereeSystem_RxData==0x00)RxHEXState=3;else RxHEXState=1;}
		else if(RxHEXState==3){RefereeSystem_RxHEXPacket[3]=RefereeSystem_RxData;RxHEXState=4;}
		else if(RxHEXState==4){RefereeSystem_RxHEXPacket[4]=RefereeSystem_RxData;if(RefereeSystem_VerifyCRC8CheckSum(RefereeSystem_RxHEXPacket,5)==1)RxHEXState=5;else RxHEXState=1;}	
		
		else if(RxHEXState==5){if(RefereeSystem_RxData==0x01)RxHEXState=6;else RxHEXState=1;}//接收命令码
		else if(RxHEXState==6){if(RefereeSystem_RxData==0x02){RxHEXState=7;pRxHEXState=0;}else RxHEXState=1;}
			
		else if(RxHEXState==7)//接收有效数据
		{
			RefereeSystem_RxHEXPacket[pRxHEXState+7]=RefereeSystem_RxData;//接收数据
			pRxHEXState++;
			
			if(pRxHEXState>=DataLength)
			{
				if(RefereeSystem_VerifyCRC16CheckSum(RefereeSystem_RxHEXPacket,22)==1)//CRC校验
				{
					RefereeSystem_ShooterStatus=(RefereeSystem_RxHEXPacket[19]&0x04)>>2;//获取发射机构状态
					RefereeSystem_Ref=RefereeSystem_RxHEXPacket[17]|((uint16_t)RefereeSystem_RxHEXPacket[18]<<8);
				}
				RxHEXState=0;
			}
		}
		
		
		else if(RxHEXState==8){if(RefereeSystem_RxData==0x00)RxHEXState=9;else RxHEXState=1;}
		else if(RxHEXState==9){RefereeSystem_RxHEXPacket2[3]=RefereeSystem_RxData;RxHEXState=10;}
		else if(RxHEXState==10){RefereeSystem_RxHEXPacket2[4]=RefereeSystem_RxData;if(RefereeSystem_VerifyCRC8CheckSum(RefereeSystem_RxHEXPacket2,5)==1)RxHEXState=11;else RxHEXState=1;}	
		
		else if(RxHEXState==11){if(RefereeSystem_RxData==0x02)RxHEXState=12;else RxHEXState=1;}//接收命令码
		else if(RxHEXState==12){if(RefereeSystem_RxData==0x02){RxHEXState=13;pRxHEXState=0;}else RxHEXState=1;}
			
		else if(RxHEXState==13)//接收有效数据
		{
			RefereeSystem_RxHEXPacket2[pRxHEXState+7]=RefereeSystem_RxData;//接收数据
			pRxHEXState++;
			
			if(pRxHEXState>=DataLength2)
			{
				if(RefereeSystem_VerifyCRC16CheckSum(RefereeSystem_RxHEXPacket2,25)==1)//CRC校验
				{
					RefereeSystem_Buffer=RefereeSystem_RxHEXPacket2[15]|((uint16_t)RefereeSystem_RxHEXPacket2[16]<<8);//获取发射机构状态
					RefereeSystem_PowerRow=(int32_t)((uint32_t)RefereeSystem_RxHEXPacket2[11]|((uint32_t)RefereeSystem_RxHEXPacket2[12]<<8)|((uint32_t)RefereeSystem_RxHEXPacket2[13]<<16)|((uint32_t)RefereeSystem_RxHEXPacket2[14]<<24));
					RefereeSystem_Power=*((float *)(&RefereeSystem_PowerRow));
				}
				RxHEXState=0;
			}
		}
	}
}
