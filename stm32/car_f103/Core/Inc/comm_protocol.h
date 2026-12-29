#ifndef __COMM_PROTOCOL_H__
#define __COMM_PROTOCOL_H__

#include "serial_port.h"

/* 指令协议层：把串口收到的字符翻译成底盘/电机动作，并回复文本
 * 指令表（单字符，调试口与 ESP32 口共用）：
 *   A 使能 / D 失能 / E 急停
 *   F 前进 / B 后退 / L 原地左转 / R 原地右转 / S 停止 / X 刹车
 *   1~7 速度 10%~70% / 0 速度 0 并停止
 *   T 单电机自检（LF→LR→RF→RR 各 1s，30%）
 *   H 握手，回 OK
 */
void Comm_Init(void);
void Comm_Poll(void);      /* 主循环反复调用：取字节 → 解析 → 执行 → 回复 */

#endif /* __COMM_PROTOCOL_H__ */
