#ifndef APP_DBG_H
#define APP_DBG_H

/*
 * 调试打印：把 printf 风格的字符串发到 USART1
 *
 * 为什么自己实现而不用标准库 printf：
 *   Keil 里让 printf 输出到串口需要勾 MicroLIB 或实现 fputc 重定向，
 *   配置五花八门容易踩坑。自己封一个最简单，不依赖任何库设置。
 *
 * 注意：这个函数是阻塞发送，115200 下 20 个字符约 1.7ms。
 *       不要在中断里调用。
 */
void uart_printf(const char *fmt, ...);

#endif /* APP_DBG_H */
