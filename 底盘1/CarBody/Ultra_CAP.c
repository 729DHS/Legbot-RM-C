#include "stm32f4xx.h"                  // Device header
#include "stm32f4xx_conf.h"
#include "RefereeSystem.h"
#include "Ultra_CAP.h"

//uint8_t Ultra_CAP_SendData(void)
//{	
//	CanTxMsg TxMessage;
//	TxMessage.StdId=0x779;//低位ID标准标识符0x200
//	TxMessage.RTR=CAN_RTR_Data;//数据帧
//	TxMessage.IDE=CAN_Id_Standard;//标准格式
//	TxMessage.DLC=0x08;//8字节数据段
//	TxMessage.Data[0]=(uint8_t)((RefereeSystem_Ref)&0x00FF);//ID1电流低八位
//	TxMessage.Data[1]=(uint8_t)(((RefereeSystem_Ref)&0xFF00)>>8);//ID1电流高八位
//	TxMessage.Data[2]=(uint8_t)(RefereeSystem_Buffer&0x00FF);//ID2电流低八位
//	TxMessage.Data[3]=(uint8_t)((RefereeSystem_Buffer&0xFF00)>>8);//ID2电流高八位
//	TxMessage.Data[4]=0;//ID3电流高八位
//	TxMessage.Data[5]=0;//ID3电流低八位
//	TxMessage.Data[6]=0;//ID4电流高八位
//	TxMessage.Data[7]=0;//ID4电流低八位
//	
//	uint8_t mbox=CAN_Transmit(CAN1,&TxMessage);//发送数据并获取邮箱号
//	uint16_t i=0;
//	while((CAN_TransmitStatus(CAN1,mbox)==CAN_TxStatus_Failed)&&(i<0xFFF))i++;//等待发送结束
//	if(i>=0xFFF)return 0;//发送失败
//	return 1;//发送成功
//}

Ultra_CAP_StatusTypedef Ultra_CAP_Status;
Ultra_CAP_InputTypedef Ultra_CAP_Input;
Ultra_CAP_OutputTypedef Ultra_CAP_Output;
Ultra_CAP_RUNTypedef Ultra_CAP_RUN;

uint8_t Ultra_CAP_Enable(uint8_t EnableFlag)
{
	CanTxMsg TxMessage;
	TxMessage.StdId=0x600;//低位ID标准标识符0x200
	TxMessage.RTR=CAN_RTR_Data;//数据帧
	TxMessage.IDE=CAN_Id_Standard;//标准格式
	TxMessage.DLC=0x04;//8字节数据段
	TxMessage.Data[0]=0;//ID1电流低八位
	TxMessage.Data[1]=2*EnableFlag;//ID1电流高八位
	TxMessage.Data[2]=0;//ID2电流低八位
	TxMessage.Data[3]=0;//ID2电流高八位
	TxMessage.Data[4]=0;//ID3电流高八位
	TxMessage.Data[5]=0;//ID3电流低八位
	TxMessage.Data[6]=0;//ID4电流高八位
	TxMessage.Data[7]=0;//ID4电流低八位
	
	uint8_t mbox=CAN_Transmit(CAN1,&TxMessage);//发送数据并获取邮箱号
	uint16_t i=0;
	while((CAN_TransmitStatus(CAN1,mbox)==CAN_TxStatus_Failed)&&(i<0xFFF))i++;//等待发送结束
	if(i>=0xFFF)return 0;//发送失败
	return 1;//发送成功
}

uint8_t Ultra_CAP_SetVoltage(float Voltage)
{
	uint16_t SetVoltage=(uint16_t)((int16_t)(Voltage*100.0f));
	CanTxMsg TxMessage;
	TxMessage.StdId=0x602;//低位ID标准标识符0x200
	TxMessage.RTR=CAN_RTR_Data;//数据帧
	TxMessage.IDE=CAN_Id_Standard;//标准格式
	TxMessage.DLC=0x04;//8字节数据段
	TxMessage.Data[0]=(uint8_t)(SetVoltage>>8);//ID1电流低八位
	TxMessage.Data[1]=(uint8_t)(SetVoltage & 0x00FF);//ID1电流高八位
	TxMessage.Data[2]=0;//ID2电流低八位
	TxMessage.Data[3]=0;//ID2电流高八位
	TxMessage.Data[4]=0;//ID3电流高八位
	TxMessage.Data[5]=0;//ID3电流低八位
	TxMessage.Data[6]=0;//ID4电流高八位
	TxMessage.Data[7]=0;//ID4电流低八位
	
	uint8_t mbox=CAN_Transmit(CAN1,&TxMessage);//发送数据并获取邮箱号
	uint16_t i=0;
	while((CAN_TransmitStatus(CAN1,mbox)==CAN_TxStatus_Failed)&&(i<0xFFF))i++;//等待发送结束
	if(i>=0xFFF)return 0;//发送失败
	return 1;//发送成功
}

uint8_t Ultra_CAP_SetCurrent(float Current)
{
	uint16_t SetCurrent=(uint16_t)((int16_t)(Current*100.0f));
	CanTxMsg TxMessage;
	TxMessage.StdId=0x603;//低位ID标准标识符0x200
	TxMessage.RTR=CAN_RTR_Data;//数据帧
	TxMessage.IDE=CAN_Id_Standard;//标准格式
	TxMessage.DLC=0x04;//8字节数据段
	TxMessage.Data[0]=(uint8_t)(SetCurrent>>8);//ID1电流低八位
	TxMessage.Data[1]=(uint8_t)(SetCurrent & 0x00FF);//ID1电流高八位
	TxMessage.Data[2]=0;//ID2电流低八位
	TxMessage.Data[3]=0;//ID2电流高八位
	TxMessage.Data[4]=0;//ID3电流高八位
	TxMessage.Data[5]=0;//ID3电流低八位
	TxMessage.Data[6]=0;//ID4电流高八位
	TxMessage.Data[7]=0;//ID4电流低八位
	
	uint8_t mbox=CAN_Transmit(CAN1,&TxMessage);//发送数据并获取邮箱号
	uint16_t i=0;
	while((CAN_TransmitStatus(CAN1,mbox)==CAN_TxStatus_Failed)&&(i<0xFFF))i++;//等待发送结束
	if(i>=0xFFF)return 0;//发送失败
	return 1;//发送成功
}

void Ultra_CAP_Init(void)
{
	Ultra_CAP_SetVoltage(22.0f);
	Ultra_CAP_SetCurrent(3);
	Ultra_CAP_Enable(1);
}

uint8_t Ultra_CAP_CANReceive(uint32_t ID)
{
	CanTxMsg TxMessage;
	TxMessage.StdId=ID;//低位ID标准标识符0x200
	TxMessage.RTR=CAN_RTR_Remote;//数据帧
	TxMessage.IDE=CAN_Id_Standard;//标准格式
	TxMessage.DLC=0x00;//8字节数据段
	
	uint8_t mbox=CAN_Transmit(CAN1,&TxMessage);//发送数据并获取邮箱号
	uint16_t i=0;
	while((CAN_TransmitStatus(CAN1,mbox)==CAN_TxStatus_Failed)&&(i<0xFFF))i++;//等待发送结束
	if(i>=0xFFF)return 0;//发送失败
	return 1;//发送成功
}

void Ultra_CAP_CANDataProcess(Ultra_CAP_ID ID,uint8_t *Data)
{
	switch(ID)
	{
		case Ultra_CAP_StatusID:
			Ultra_CAP_Status.Status.Ready=Data[1] & 0x01;
			Ultra_CAP_Status.Status.Run=(Data[1] & 0x02)>>1;
			Ultra_CAP_Status.Status.Warming=(Data[1] & 0x04)>>2;
			Ultra_CAP_Status.Status.PowerSwitch=(Data[1] & 0x08)>>3;
			Ultra_CAP_Status.Status.LoadSwitch=(Data[1] & 0x10)>>4;
			Ultra_CAP_Status.Status.ConstantCurrent=(Data[1] & 0x20)>>5;
			Ultra_CAP_Status.Status.ConstantVoltage=(Data[1] & 0x40)>>6;
			Ultra_CAP_Status.Status.ConstantPower=(Data[1] & 0x80)>>7;
			Ultra_CAP_Status.Status.Error=(Data[0] & 0x80)>>15;
		
			Ultra_CAP_Status.Error.NoError=Data[3] & 0x01;
			Ultra_CAP_Status.Error.InputUnderVoltage=(Data[3] & 0x02)>>1;
			Ultra_CAP_Status.Error.InputOverVoltage=(Data[3] & 0x04)>>2;
			Ultra_CAP_Status.Error.InputOverCurrent=(Data[3] & 0x08)>>3;
			Ultra_CAP_Status.Error.InputOverPower=(Data[3] & 0x10)>>4;
			Ultra_CAP_Status.Error.OverTemperatureProtect=(Data[3] & 0x20)>>5;
			Ultra_CAP_Status.Error.UnderTemperatureProtect=(Data[3] & 0x40)>>6;
			Ultra_CAP_Status.Error.OutputOverVoltage=(Data[3] & 0x80)>>7;
			Ultra_CAP_Status.Error.OutputOverCurrent=(Data[2] & 0x01)>>8;
			Ultra_CAP_Status.Error.OutputOverPower=(Data[2] & 0x02)>>9;
			Ultra_CAP_Status.Error.OverZeroDrift=(Data[2] & 0x04)>>10;
			Ultra_CAP_Status.Error.ReverseConnectionError=(Data[2] & 0x08)>>11;
			Ultra_CAP_Status.Error.UncontrolledError=(Data[2] & 0x10)>>12;
			Ultra_CAP_Status.Error.CommunicationError=(Data[2] & 0x20)>>13;
			Ultra_CAP_Status.Error.EEPROM_Error=(Data[2] & 0x40)>>14;
			break;
		case Ultra_CAP_InputID:
			Ultra_CAP_Input.Input_Power=((uint16_t)Data[0]<<8 | Data[1])*0.01f;
			Ultra_CAP_Input.Input_Voltage=((uint16_t)Data[2]<<8 | Data[3])*0.01f;
			Ultra_CAP_Input.Input_Current=((uint16_t)Data[4]<<8 | Data[5])*0.01f;
			break;
		case Ultra_CAP_OutputID:
			Ultra_CAP_Output.Output_Power=((uint16_t)Data[0]<<8 | Data[1])*0.01f;
			Ultra_CAP_Output.Output_Voltage=((uint16_t)Data[2]<<8 | Data[3])*0.01f;
			Ultra_CAP_Output.Output_Current=((uint16_t)Data[4]<<8 | Data[5])*0.01f;
			break;
		case Ultra_CAP_RUNID:
			Ultra_CAP_RUN.Temperature=((uint16_t)Data[0]<<8 | Data[1])*0.1f;
			Ultra_CAP_RUN.Total_RunTime=(uint16_t)Data[2]<<8 | Data[3];
			Ultra_CAP_RUN.This_RunTime=(uint16_t)Data[4]<<8 | Data[5];
			break;
	}
}

uint8_t Ultra_CAP_SendData(void)
{	
	uint16_t SetPower=(uint16_t)((int16_t)(RefereeSystem_Ref*100.0f));
	CanTxMsg TxMessage;
	TxMessage.StdId=0x601;//低位ID标准标识符0x200
	TxMessage.RTR=CAN_RTR_Data;//数据帧
	TxMessage.IDE=CAN_Id_Standard;//标准格式
	TxMessage.DLC=0x04;//8字节数据段
	TxMessage.Data[0]=(uint8_t)(SetPower>>8);//ID1电流低八位
	TxMessage.Data[1]=(uint8_t)(SetPower & 0x00FF);//ID1电流高八位
	TxMessage.Data[2]=0;//ID2电流低八位
	TxMessage.Data[3]=0;//ID2电流高八位
	
	uint8_t mbox=CAN_Transmit(CAN1,&TxMessage);//发送数据并获取邮箱号
	uint16_t i=0;
	while((CAN_TransmitStatus(CAN1,mbox)==CAN_TxStatus_Failed)&&(i<0xFFF))i++;//等待发送结束
	if(i>=0xFFF)return 0;//发送失败
	return 1;//发送成功
}
