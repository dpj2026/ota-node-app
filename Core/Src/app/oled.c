#include "main.h"
#include "app/oled_font.h"
#include "gpio.h"

/* ============================================================
 * 软件 I2C 延时
 *
 * 为什么必须有：
 *   F407 跑 168MHz，HAL_GPIO_WritePin 一次调用只要几十纳秒。
 *   而 SSD1306 的 I2C 时钟上限是 400kHz（每位 2.5µs）。
 *   不加延时 SCL 会跑到几 MHz —— 超出几十倍，芯片完全收不到。
 *
 *   原来那份驱动是从 F103(72MHz) 搬来的，在 F103 上速度刚好，
 *   换到 F407 就必须补延时。
 *
 * 50 次 volatile 循环 ≈ 2.4µs @168MHz，SCL 约 300kHz。
 * 用 volatile 是为了防止编译器把空循环优化掉。
 * ============================================================ */
static void i2c_delay(void)
{
  volatile uint32_t n = 50U;

  while (n > 0U)
  {
    n--;
  }
}

/*引脚配置*/
#define OLED_W_SCL(x)  do { HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, (x) ? GPIO_PIN_SET : GPIO_PIN_RESET); i2c_delay(); } while (0)
#define OLED_W_SDA(x)  do { HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, (x) ? GPIO_PIN_SET : GPIO_PIN_RESET); i2c_delay(); } while (0)

/*引脚初始化*/
void OLED_I2C_Init(void)
{
   /* MX_GPIO_Init();  main() 已调用过一次，这里重复；PB8/PB9 的配置在那边完成 */
	OLED_W_SCL(1);
	OLED_W_SDA(1);
}

/**
  * @brief  I2C开始
  * @param  无
  * @retval 无
  */
void OLED_I2C_Start(void)
{
	OLED_W_SDA(1);
	OLED_W_SCL(1);
	OLED_W_SDA(0);
	OLED_W_SCL(0);
}

/**
  * @brief  I2C停止
  * @param  无
  * @retval 无
  */
void OLED_I2C_Stop(void)
{
	OLED_W_SDA(0);
	OLED_W_SCL(1);
	OLED_W_SDA(1);
}

/**
  * @brief  I2C发送一个字节
  * @param  Byte 要发送的一个字节
  * @retval 无
  */
void OLED_I2C_SendByte(uint8_t Byte)
{
	uint8_t i;
	for (i = 0; i < 8; i++)
	{
		OLED_W_SDA(!!(Byte & (0x80 >> i)));
		OLED_W_SCL(1);
		OLED_W_SCL(0);
	}
	OLED_W_SCL(1);	//额外的一个时钟，不处理应答信号
	OLED_W_SCL(0);
}

/**
  * @brief  OLED写命令
  * @param  Command 要写入的命令
  * @retval 无
  */
void OLED_WriteCommand(uint8_t Command)
{
	OLED_I2C_Start();
	OLED_I2C_SendByte(0x78);		//从机地址
	OLED_I2C_SendByte(0x00);		//写命令
	OLED_I2C_SendByte(Command); 
	OLED_I2C_Stop();
}

/**
  * @brief  OLED写数据
  * @param  Data 要写入的数据
  * @retval 无
  */
void OLED_WriteData(uint8_t Data)
{
	OLED_I2C_Start();
	OLED_I2C_SendByte(0x78);		//从机地址
	OLED_I2C_SendByte(0x40);		//写数据
	OLED_I2C_SendByte(Data);
	OLED_I2C_Stop();
}

/**
  * @brief  OLED设置光标位置
  * @param  Y 以左上角为原点，向下方向的坐标，范围：0~7
  * @param  X 以左上角为原点，向右方向的坐标，范围：0~127
  * @retval 无
  */
void OLED_SetCursor(uint8_t Y, uint8_t X)
{
	OLED_WriteCommand(0xB0 | Y);					//设置Y位置
	OLED_WriteCommand(0x10 | ((X & 0xF0) >> 4));	//设置X位置高4位
	OLED_WriteCommand(0x00 | (X & 0x0F));			//设置X位置低4位
}

/**
  * @brief  OLED清屏
  * @param  无
  * @retval 无
  */
void OLED_Clear(void)
{  
	uint8_t i, j;
	for (j = 0; j < 8; j++)
	{
		OLED_SetCursor(j, 0);
		for(i = 0; i < 128; i++)
		{
			OLED_WriteData(0x00);
		}
	}
}

/**
  * @brief  OLED显示一个字符
  * @param  Line 行位置，范围：1~4
  * @param  Column 列位置，范围：1~16
  * @param  Char 要显示的一个字符，范围：ASCII可见字符
  * @retval 无
  */
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char)
{      	
	uint8_t i;
	OLED_SetCursor((Line - 1) * 2, (Column - 1) * 8);		//设置光标位置在上半部分
	for (i = 0; i < 8; i++)
	{
		OLED_WriteData(OLED_F8x16[Char - ' '][i]);			//显示上半部分内容
	}
	OLED_SetCursor((Line - 1) * 2 + 1, (Column - 1) * 8);	//设置光标位置在下半部分
	for (i = 0; i < 8; i++)
	{
		OLED_WriteData(OLED_F8x16[Char - ' '][i + 8]);		//显示下半部分内容
	}
}

/**
  * @brief  OLED显示字符串
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  String 要显示的字符串，范围：ASCII可见字符
  * @retval 无
  */
void OLED_ShowString(uint8_t Line, uint8_t Column, char *String)
{
	uint8_t i;
	for (i = 0; String[i] != '\0'; i++)
	{
		OLED_ShowChar(Line, Column + i, String[i]);
	}
}

/**
  * @brief  OLED次方函数
  * @retval 返回值等于X的Y次方
  */
uint32_t OLED_Pow(uint32_t X, uint32_t Y)
{
	uint32_t Result = 1;
	while (Y--)
	{
		Result *= X;
	}
	return Result;
}

/**
  * @brief  OLED显示数字（十进制，正数）
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  Number 要显示的数字，范围：0~4294967295
  * @param  Length 要显示数字的长度，范围：1~10
  * @retval 无
  */
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
	uint8_t i;
	for (i = 0; i < Length; i++)							
	{
		OLED_ShowChar(Line, Column + i, Number / OLED_Pow(10, Length - i - 1) % 10 + '0');
	}
}

/**
  * @brief  OLED显示数字（十进制，带符号数）
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  Number 要显示的数字，范围：-2147483648~2147483647
  * @param  Length 要显示数字的长度，范围：1~10
  * @retval 无
  */
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length)
{
	uint8_t i;
	uint32_t Number1;
	if (Number >= 0)
	{
		OLED_ShowChar(Line, Column, '+');
		Number1 = Number;
	}
	else
	{
		OLED_ShowChar(Line, Column, '-');
		Number1 = -Number;
	}
	for (i = 0; i < Length; i++)							
	{
		OLED_ShowChar(Line, Column + i + 1, Number1 / OLED_Pow(10, Length - i - 1) % 10 + '0');
	}
}

/**
  * @brief  OLED显示数字（十六进制，正数）
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  Number 要显示的数字，范围：0~0xFFFFFFFF
  * @param  Length 要显示数字的长度，范围：1~8
  * @retval 无
  */
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
	uint8_t i, SingleNumber;
	for (i = 0; i < Length; i++)							
	{
		SingleNumber = Number / OLED_Pow(16, Length - i - 1) % 16;
		if (SingleNumber < 10)
		{
			OLED_ShowChar(Line, Column + i, SingleNumber + '0');
		}
		else
		{
			OLED_ShowChar(Line, Column + i, SingleNumber - 10 + 'A');
		}
	}
}

/**
  * @brief  OLED显示数字（二进制，正数）
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  Number 要显示的数字，范围：0~1111 1111 1111 1111
  * @param  Length 要显示数字的长度，范围：1~16
  * @retval 无
  */
void OLED_ShowBinNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
	uint8_t i;
	for (i = 0; i < Length; i++)							
	{
		OLED_ShowChar(Line, Column + i, Number / OLED_Pow(2, Length - i - 1) % 2 + '0');
	}
}

/**
  * @brief  OLED初始化
  * @param  无
  * @retval 无
  */
void OLED_Init(void)
{
	uint32_t i, j;
	
	for (i = 0; i < 1000; i++)			//上电延时
	{
		for (j = 0; j < 1000; j++);
	}
	
	OLED_I2C_Init();			//端口初始化
	
	OLED_WriteCommand(0xAE);	//关闭显示
	
	OLED_WriteCommand(0xD5);	//设置显示时钟分频比/振荡器频率
	OLED_WriteCommand(0x80);
	
	OLED_WriteCommand(0xA8);	//设置多路复用率
	OLED_WriteCommand(0x3F);
	
	OLED_WriteCommand(0xD3);	//设置显示偏移
	OLED_WriteCommand(0x00);
	
	OLED_WriteCommand(0x40);	//设置显示开始行
	
	OLED_WriteCommand(0xA1);	//设置左右方向，0xA1正常 0xA0左右反置
	
	OLED_WriteCommand(0xC8);	//设置上下方向，0xC8正常 0xC0上下反置

	OLED_WriteCommand(0xDA);	//设置COM引脚硬件配置
	OLED_WriteCommand(0x12);
	
	OLED_WriteCommand(0x81);	//设置对比度控制
	OLED_WriteCommand(0xCF);

	OLED_WriteCommand(0xD9);	//设置预充电周期
	OLED_WriteCommand(0xF1);

	OLED_WriteCommand(0xDB);	//设置VCOMH取消选择级别
	OLED_WriteCommand(0x30);

	OLED_WriteCommand(0xA4);	//设置整个显示打开/关闭

	OLED_WriteCommand(0xA6);	//设置正常/倒转显示

	OLED_WriteCommand(0x8D);	//设置充电泵
	OLED_WriteCommand(0x14);

	OLED_WriteCommand(0xAF);	//开启显示
		
	OLED_Clear();				//OLED清屏
}

/**
  * @brief  放大 2 倍显示字符串（8x16 字模 → 16x32 像素）
  * @param  Page   起始页（0~4），一个字符占 4 页 = 32 像素高
  * @param  Column 起始列（0~127），一个字符占 16 像素宽
  * @note   原理：把字模里每个"1"像素画成 2x2 的方块 ——
  *           水平方向：同一列数据写两次（列 i → 列 2i、2i+1）
  *           垂直方向：每个 bit 复制成两个 bit（bit b → bit 2b、2b+1）
  */
void OLED_ShowBigString(uint8_t Page, uint8_t Column, char *String)
{
	uint8_t i, b, n = 0;
	uint16_t v;
	uint8_t x;

	while ((*String != '\0') && ((Column + n * 16U) < 128U))
	{
		const uint8_t *font = OLED_F8x16[(uint8_t)(*String) - (uint8_t)' '];

		for (i = 0U; i < 8U; i++)          /* 一个字 8 列源数据 */
		{
			x = (uint8_t)(Column + n * 16U + i * 2U);

			/* 上半部分：font[0..7] → 目标页 Page、Page+1 */
			v = 0U;
			for (b = 0U; b < 8U; b++) { if ((font[i] & (1U << b)) != 0U) { v |= (uint16_t)(3U << (b * 2U)); } }
			OLED_SetCursor(Page,       x);      OLED_WriteData((uint8_t)(v & 0xFFU));
			OLED_SetCursor(Page,       x + 1U); OLED_WriteData((uint8_t)(v & 0xFFU));
			OLED_SetCursor(Page + 1U,  x);      OLED_WriteData((uint8_t)(v >> 8));
			OLED_SetCursor(Page + 1U,  x + 1U); OLED_WriteData((uint8_t)(v >> 8));

			/* 下半部分：font[8..15] → 目标页 Page+2、Page+3 */
			v = 0U;
			for (b = 0U; b < 8U; b++) { if ((font[i + 8U] & (1U << b)) != 0U) { v |= (uint16_t)(3U << (b * 2U)); } }
			OLED_SetCursor(Page + 2U,  x);      OLED_WriteData((uint8_t)(v & 0xFFU));
			OLED_SetCursor(Page + 2U,  x + 1U); OLED_WriteData((uint8_t)(v & 0xFFU));
			OLED_SetCursor(Page + 3U,  x);      OLED_WriteData((uint8_t)(v >> 8));
			OLED_SetCursor(Page + 3U,  x + 1U); OLED_WriteData((uint8_t)(v >> 8));
		}

		String++;
		n++;
	}
}

/**
  * @brief  放大 2 倍显示有符号整数
  */
void OLED_ShowBigNum(uint8_t Page, uint8_t Column, int32_t Number)
{
	char buf[8];
	char tmp[8];
	uint8_t i = 0U, n = 0U, j;

	if (Number < 0) { buf[n++] = '-'; Number = -Number; }
	if (Number == 0) { tmp[i++] = '0'; }
	while (Number > 0) { tmp[i++] = (char)('0' + (Number % 10)); Number /= 10; }
	for (j = 0U; j < i; j++) { buf[n++] = tmp[i - 1U - j]; }
	buf[n] = '\0';

	OLED_ShowBigString(Page, Column, buf);
}
