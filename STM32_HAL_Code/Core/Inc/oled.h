#ifndef __OLED_H__
#define __OLED_H__

#include "main.h"


#define OLED_ADDR 0x78
#define OLED_WIDTH 128
#define OLED_HEIGHT 64

// 外部声明 I2C1 句柄
extern I2C_HandleTypeDef hi2c1;

void OLED_Init(void);
void OLED_Clear(void);
void OLED_Update(void);
void OLED_ShowChar(uint8_t x, uint8_t y, char ch);
void OLED_ShowString(uint8_t x, uint8_t y, char* str);
void OLED_ShowNum(uint8_t x, uint8_t y, uint16_t num, uint8_t len);
void OLED_ClearArea(uint8_t x, uint8_t y, uint8_t w, uint8_t h);

#endif
