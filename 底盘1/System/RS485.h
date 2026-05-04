#ifndef __RS485_H
#define __RS485_H

extern uint8_t RS485_RxFlag;//RS485接收完成标志位

void RS485_Init(void);//RS485初始化
void RS485_SendByte(uint8_t Byte);//RS485发送一个字节
void RS485_SendArray(uint8_t *Array,uint16_t Length);//RS485发送一个数组

#endif
