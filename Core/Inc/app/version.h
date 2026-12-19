#ifndef APP_VERSION_H
#define APP_VERSION_H

/*
 * App 版本码
 *
 * 这一个数字同时决定三件事，保证它们永远一致：
 *   1. 串口打印的版本号   APP v1.0.%d
 *   2. OLED 第一行显示的版本号
 *   3. LED2 闪几下
 *
 * 为什么要单独放一个头文件：
 *   原来定义在 main.c 里，但 freertos.c 的 StartTask1 也要用它
 *   （闪码），同一份源码重复定义容易不一致。
 *
 * 每出一个新演示固件就 +1，升级后肉眼一看屏/灯就知道换没换。
 */
#define APP_VER_CODE   1

#endif /* APP_VERSION_H */
