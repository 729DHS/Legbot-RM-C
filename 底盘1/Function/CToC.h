#ifndef __CTOC_H
#define __CTOC_H

#define CToC_MasterID1	0x019//主机ID1

#define CToC_SlaveID1	0x149//从机ID1
#define CToC_SlaveID2	0x189//从机ID2

void CToC_SlaveInit(void);//板间通讯从机初始化
uint8_t CToC_SlaveSendRefereeSystemData(void);//板间通讯从机发送裁判系统数据

#endif
