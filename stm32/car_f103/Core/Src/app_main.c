#include "app_main.h"
#include "motor.h"
#include "serial_port.h"
#include "comm_protocol.h"
#include "chassis.h"

/* 初始化顺序（不能乱）：
 *   1. Motor_Init   : STBY 低 → 方向/PWM 归零 → 启动 TIM3 四路 PWM
 *   2. Serial_Init  : 打开串口接收中断（只入缓冲）
 *   3. Comm_Init    : 打印 BOOT 日志行 + STM32 CAR READY
 *   4. Chassis_Init : 状态机置 DISARMED
 */
void App_Init(void)
{
    Motor_Init();
    Serial_Init();
    Comm_Init();
    Chassis_Init();
}

/* 主循环：全部非阻塞
 *   Comm_Poll      : 取串口字节 → 解析指令 → 调 chassis/motor → 回复
 *   Chassis_Update : 10ms 节拍推进软启动斜坡 + 超时保护
 */
void App_Loop(void)
{
    Comm_Poll();
    Chassis_Update();
}
