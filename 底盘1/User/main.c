#include "stm32f4xx.h"                  // Device header
#include "stm32f4xx_conf.h"
#include <stdio.h>
#include "RM_C.h"

int main()
{
	Warming_Init();//报警初始化
	Delay_s(2);//延时,等待校准和模块启动
	UART2_Init();
	RefereeSystem_ReceiveInit();//裁判系统数据接收初始化
	LinkCheck_Init();//连接检测初始化
	//Ultra_CAP_Init();
	CloseLoopControl_Init();//闭环控制初始化
	while(1)
	{
		printf("%f,%f\n",RefereeSystem_Power,Mecanum_Power);
		CToC_SlaveSendRefereeSystemData();//向主机发送裁判系统数据
		//Ultra_CAP_SendData();
		//if(CAN_CAN1IDList[CAN_IDSelect][0]==CAN_Ultra_CAP)Ultra_CAP_CANReceive(CAN_CAN1IDList[CAN_IDSelect][1]);
		//Ultra_CAP_SendData();
		Delay_us(2000);
	}
}

