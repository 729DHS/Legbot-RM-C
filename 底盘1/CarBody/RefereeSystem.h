#ifndef __REFEREESYSTEM_H
#define __REFEREESYSTEM_H

extern uint8_t RefereeSystem_ShooterStatus;//裁判系统接收数据缓冲区
extern uint16_t RefereeSystem_Buffer;//发射机构状态,0-发射机构未上电,1-发射机构上电
extern float RefereeSystem_Power;//发射机构状态,0-发射机构未上电,1-发射机构上电
extern uint16_t RefereeSystem_Ref;//发射机构状态,0-发射机构未上电,1-发射机构上电

void RefereeSystem_ReceiveInit(void);//裁判系统接收初始化

#endif
