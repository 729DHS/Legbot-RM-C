#ifndef __SPI_H
#define __SPI_H

void SPI_SPIInit(void);//硬件SPI初始化
void SPI_Start(void);//硬件SPI数据交换开始
void SPI_Stop(void);//硬件SPI数据交换结束
uint8_t SPI_Swap8bits(uint8_t SendByte);//硬件SPI交换一次8bits数据
uint8_t SPI_SwapByte(uint8_t Address,uint8_t SendByte);//硬件SPI交换一个字节数据
void SPI_SwapData(uint8_t Address,uint8_t *SendData,uint16_t Length,uint8_t *ReceiveData);//硬件SPI交换数据

#endif
