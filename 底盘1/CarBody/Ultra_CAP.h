#ifndef __ULTRA_CAP_H
#define __ULTRA_CAP_H

typedef enum
{
	Ultra_CAP_StatusID=0x610,//ID1
	Ultra_CAP_InputID=0x611,//ID2
	Ultra_CAP_OutputID=0x612,//ID3
	Ultra_CAP_RUNID=0x613,//ID4
}Ultra_CAP_ID;//GM6020电机ID号枚举

typedef struct
{
	uint8_t Ready;
	uint8_t Run;
	uint8_t Warming;
	uint8_t PowerSwitch;
	uint8_t LoadSwitch;
	uint8_t ConstantCurrent;
	uint8_t ConstantVoltage;
	uint8_t ConstantPower;
	uint8_t Error;
}Ultra_CAP_StatusList;

typedef struct
{
	uint8_t NoError;
	uint8_t InputUnderVoltage;
	uint8_t InputOverVoltage;
	uint8_t InputOverCurrent;
	uint8_t InputOverPower;
	uint8_t OverTemperatureProtect;
	uint8_t UnderTemperatureProtect;
	uint8_t OutputOverVoltage;
	uint8_t OutputOverCurrent;
	uint8_t OutputOverPower;
	uint8_t OverZeroDrift;
	uint8_t ReverseConnectionError;
	uint8_t UncontrolledError;
	uint8_t CommunicationError;
	uint8_t EEPROM_Error;
}Ultra_CAP_ErrorList;

typedef struct
{
	Ultra_CAP_StatusList Status;
	Ultra_CAP_ErrorList Error; 
}Ultra_CAP_StatusTypedef;

typedef struct
{
	float Input_Power;
	float Input_Voltage;
	float Input_Current;
}Ultra_CAP_InputTypedef;

typedef struct
{
	float Output_Power;
	float Output_Voltage;
	float Output_Current;
}Ultra_CAP_OutputTypedef;

typedef struct
{
	float Temperature;
	uint16_t Total_RunTime;
	uint16_t This_RunTime;
}Ultra_CAP_RUNTypedef;

extern Ultra_CAP_StatusTypedef Ultra_CAP_Status;
extern Ultra_CAP_InputTypedef Ultra_CAP_Input;
extern Ultra_CAP_OutputTypedef Ultra_CAP_Output;
extern Ultra_CAP_RUNTypedef Ultra_CAP_RUN;

void Ultra_CAP_Init(void);
uint8_t Ultra_CAP_CANReceive(uint32_t ID);
void Ultra_CAP_CANDataProcess(Ultra_CAP_ID ID,uint8_t *Data);
uint8_t Ultra_CAP_SendData(void);

#endif
