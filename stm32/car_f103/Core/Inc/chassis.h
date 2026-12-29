#ifndef __CHASSIS_H__
#define __CHASSIS_H__

#include "motor.h"

/* 底盘状态机：
 *   DISARMED 失能（STBY 低）
 *   IDLE     已使能但没在动
 *   RUN      正在运动（软启动斜坡进行中/已完成）
 *   ESTOP    急停锁定，必须重新 A 才能恢复
 */
typedef enum {
    CHASSIS_DISARMED = 0,
    CHASSIS_IDLE,
    CHASSIS_RUN,
    CHASSIS_ESTOP
} chassis_state_t;

void            Chassis_Init(void);
void            Chassis_Update(void);        /* 主循环周期调用：软启动斜坡、超时停车 */

void            Chassis_Arm(uint8_t on);     /* on=1 使能；on=0 停止并失能 */
void            Chassis_EStop(void);         /* 急停：立即停止并失能并锁定 */
void            Chassis_SetSpeed(uint8_t percent);

void            Chassis_Forward(void);
void            Chassis_Backward(void);
void            Chassis_TurnLeft(void);
void            Chassis_TurnRight(void);
void            Chassis_Stop(void);
void            Chassis_Brake(void);

chassis_state_t Chassis_GetState(void);
uint8_t         Chassis_GetSpeed(void);
void            Chassis_NotifyCmd(void);     /* 每收到一条指令调用，刷新超时计时 */

#endif /* __CHASSIS_H__ */
