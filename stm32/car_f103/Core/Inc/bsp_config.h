#ifndef __BSP_CONFIG_H__
#define __BSP_CONFIG_H__

#include "main.h"

/* ==========================================================
 * 本文件是所有硬件引脚与运行参数的唯一配置点
 * 改引脚、改速度上限、改软启动时间，只改这里
 * ========================================================== */

/* ---------- 驱动板使能 STBY（上电必须为低，防止抽车） ---------- */
#define STBY_F_PORT        GPIOA
#define STBY_F_PIN         GPIO_PIN_8     /* 板1（前轮）STBY */
#define STBY_R_PORT        GPIOA
#define STBY_R_PIN         GPIO_PIN_11    /* 板2（后轮）STBY */

/* ---------- 运行参数 ---------- */
#define MOTOR_DUTY_LIMIT     70U   /* 全局占空比上限 %（7.4V×70%≈5.9V，保护 6V 电机） */
#define MOTOR_DUTY_DEFAULT   30U   /* 默认速度档 % */
#define MOTOR_SOFT_START_MS  300U  /* 起步软启动斜坡时间 ms（减轻启动电流冲击） */
#define COMM_TIMEOUT_MS      500U  /* 遥控模式失联自动停车时间 ms */

/* ---------- 功能开关：1 = 开，0 = 关 ---------- */
#define CFG_USE_SOFT_START   1     /* 软启动：F/B/L/R 时占空比逐渐爬升 */
#define CFG_USE_CMD_TIMEOUT  0     /* 失联自动停车：一期有线调试先关，接 ESP32 后改 1 */
#define CFG_USE_LINK_UART    0     /* USART2(ESP32) 接收中断：需先在 CubeMX 打开
                                    * USART2 global interrupt 并重新生成后，再改为 1 */

#endif /* __BSP_CONFIG_H__ */
