#ifndef __SERIAL_PORT_H__
#define __SERIAL_PORT_H__

#include "main.h"

/* 串口抽象：只负责收发字节，不解析指令内容
 * USART1 = 调试口（USB-TTL，115200）
 * USART2 = 通信口（ESP32，二期，115200）
 */
typedef enum {
    SERIAL_DEBUG = 0,   /* USART1 PA9/PA10 */
    SERIAL_LINK  = 1,   /* USART2 PA2/PA3 */
    SERIAL_PORT_NUM
} serial_port_t;

void    Serial_Init(void);                              /* 开接收中断 */
int     Serial_ReadByte(serial_port_t port);            /* 有数据返回 0~255；无数据返回 -1 */
void    Serial_SendByte(serial_port_t port, uint8_t c);
void    Serial_SendString(serial_port_t port, const char *s);

#endif /* __SERIAL_PORT_H__ */
