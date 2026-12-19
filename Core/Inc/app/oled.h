#ifndef __OLED_H
#define __OLED_H
#include "main.h"
void OLED_Init(void);
void OLED_WriteCommand(uint8_t Command);   /* 底层：发一条命令（0xAE = 休眠） */
void OLED_Clear(void);
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char);
void OLED_ShowString(uint8_t Line, uint8_t Column, char *String);
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length);
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);
void OLED_ShowBinNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length);

void OLED_ShowBigString(uint8_t Page, uint8_t Column, char *String);
void OLED_ShowBigNum(uint8_t Page, uint8_t Column, int32_t Number);

#endif
