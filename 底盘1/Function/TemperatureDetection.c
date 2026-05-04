#include "stm32f4xx.h"                  // Device header
#include "stm32f4xx_conf.h"
#include "VREFVerify.h"
#include "Delay.h"

/*
 *函数简介:温度读取初始化
 *参数说明:无
 *返回类型:无
 *备注:ADC为非连续非扫描独立模式,单通道无DMA,数据右对齐,分辨率为12bits,软件触发
 *备注:在使用前请先校验V_REF
 *备注:ADCCLK=PCLK/ADC_Prescaler预分频值=84MHz/ADC_Prescaler,默认2分频,ADCCLK=42MHz(大约0.024us)
 *备注:转换一次所需时间:T=采样周期+转换周期=(采样周期+分辨率)*ADCCLK,默认T=(3+12)*(1/42MHz)≈0.36us
 */
void TemperatureDetection_Init(void)
{
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1,ENABLE);//开启时钟
	
	ADC_RegularChannelConfig(ADC1,ADC_Channel_16,1,ADC_SampleTime_3Cycles);//选择规则组输入通道ADC1通道ADC_Channel_16为序列1,采样时间3ADCCLK
	
	ADC_CommonInitTypeDef ADC_CommonInitStructure;
	ADC_CommonInitStructure.ADC_Mode=ADC_Mode_Independent;//独立模式
	ADC_CommonInitStructure.ADC_DMAAccessMode=ADC_DMAAccessMode_Disabled;//不开启DMA
	ADC_CommonInitStructure.ADC_Prescaler=ADC_Prescaler_Div2;//预分频为2
	ADC_CommonInitStructure.ADC_TwoSamplingDelay=ADC_TwoSamplingDelay_5Cycles;//2个采样阶段之间的延迟,在双重或三重交错模式下使用,此处随意设置
	ADC_CommonInit(&ADC_CommonInitStructure);
	
	ADC_InitTypeDef ADC_InitStructure;
	ADC_InitStructure.ADC_ContinuousConvMode=DISABLE;//配置为非连续转换
	ADC_InitStructure.ADC_ScanConvMode=DISABLE;//配置为非扫描
	ADC_InitStructure.ADC_DataAlign=ADC_DataAlign_Right;//配置为数据右对齐
	ADC_InitStructure.ADC_NbrOfConversion=1;//通道数1
	ADC_InitStructure.ADC_Resolution=ADC_Resolution_12b;//分辨率为12bits
	ADC_InitStructure.ADC_ExternalTrigConv=ADC_ExternalTrigConv_Ext_IT11;//外部事件选择,软件触发下此位无意义
	ADC_InitStructure.ADC_ExternalTrigConvEdge=ADC_ExternalTrigConvEdge_None;//配置为软件触发(不使用外部触发)
	ADC_Init(ADC1,&ADC_InitStructure);//初始化ADC1
	
	ADC_TempSensorVrefintCmd(ENABLE);//开启温度传感器和V_REF的通道
	ADC_Cmd(ADC1,ENABLE);//启动ADC1
	Delay_s(1);//等待唤醒
}

/*
 *函数简介:读取温度
 *参数说明:无
 *返回类型:主控芯片的温度
 *备注:采集1000次取平均值,用时t=1000*T=1000*(15/42MHz)≈357.14us
 *备注:温度电压方程Temperature=(V-V_25)/Avg_Slope+25
 *备注:根据实际测试,线性回归拟合得到拟合方程:
 *		Temperature=(V-V_25)/Avg_Slope+25=(V-0.76)/0.0025+25
 *				   =((V_ADCGet-0.158469)*(1-0.029334)*22/222-0.76)/0.0025+25=((ADC_OUT/22*222-0.158469)*(1-0.029334)*22/222-0.76)/0.0025+25
 *				   =(((sum/1000.0/V_REF*1.2/22*222-0.317662)/(1-0.046050))*22/222-0.76)/0.0025+25;
 *				   =((sum*0.0012/V_REF-0.031480)*1.048273-0.76)*400+25
 *				   =sum*0.503171/V_REF-13.199854-279
 *				   =sum*0.503171/V_REF-292.199854
 */
float TemperatureDetection_GetTemperature(void)
{
	uint64_t sum=0;//1000次累计值
	for(uint16_t i=0;i<1000;i++)//采集1000次
	{
		ADC_RegularChannelConfig(ADC1,ADC_Channel_16,1,ADC_SampleTime_3Cycles);//选择规则组输入通道ADC1通道ADC_Channel_16为序列1,采样时间3ADCCLK
		ADC_SoftwareStartConv(ADC1);//软件触发转换开始
		while(ADC_GetFlagStatus(ADC1,ADC_FLAG_EOC)==RESET);//等待转换完成
		sum+=ADC_GetConversionValue(ADC1);//累计
	}
	return sum*0.503171f/V_REF-292.199854f;
}
