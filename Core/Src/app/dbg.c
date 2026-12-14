#include "main.h"
#include "usart.h"
#include <stdio.h>
#include <stdarg.h>
#include "app/dbg.h"

/*
 * 发送缓冲区。
 * 放 static（.bss）而不是函数里：栈只有 1KB，
 * 每次调用在栈上开 128 字节太奢侈。
 */
static char g_tx_buf[128];

void uart_printf(const char *fmt, ...)
{
  va_list ap;
  int     len;

  va_start(ap, fmt);
  len = vsnprintf(g_tx_buf, sizeof(g_tx_buf), fmt, ap);
  va_end(ap);

  if (len > 0)
  {
    /* vsnprintf 返回值是"如果空间够本应写多少"，
       可能超过缓冲区大小，必须截断，否则会发出越界数据 */
    if (len > (int)sizeof(g_tx_buf) - 1)
    {
      len = (int)sizeof(g_tx_buf) - 1;
    }

    HAL_UART_Transmit(&huart1, (uint8_t *)g_tx_buf, (uint16_t)len, 100);
  }
}
