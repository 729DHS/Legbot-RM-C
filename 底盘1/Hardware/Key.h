#ifndef __KEY_H
#define __KEY_H

void Key_Init(void);//按键初始化
void Key(void);//按键函数
void Key_InterruptInit(void);//按键外部中断初始化
void Key_TIMScanInit(void);//按键定时器扫描初始化

#endif
