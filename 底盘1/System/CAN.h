#ifndef __CAN_H
#define __CAN_H

typedef enum
{
	CAN_M3508=0,//M3508
	CAN_M2006,//M2006
	CAN_GM6020,//GM6020
	CAN_RoboMasterC,//C板
	CAN_Ultra_CAP,//C板
}CAN_MotorModel;//CAN总线设备分类枚举

extern uint8_t CAN_DeviceNumber;//CAN总线上设备数量
extern uint8_t CAN_IDSelect;//CAN总线上ID列表选择位
extern uint32_t CAN_CAN1IDList[10][2];//CAN1总线上设备ID列表
extern uint32_t CAN_CAN2IDList[10][2];//CAN2总线上设备ID列表

void CAN_CANInit(void);//CAN总线初始化

#endif
