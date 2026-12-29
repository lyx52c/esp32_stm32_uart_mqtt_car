#ifndef __MOTOR_H__
#define __MOTOR_H__

#include "bsp_config.h"

/* 电机编号：与实物接线一一对应（板1 管前轮、板2 管后轮）
 *   MOT_LF 左前：板1 A 路，PWM=PA6(TIM3_CH1)，方向 PB8/PB9
 *   MOT_LR 左后：板2 A 路，PWM=PB0(TIM3_CH3)，方向 PB14/PB15
 *   MOT_RF 右前：板1 B 路，PWM=PA7(TIM3_CH2)，方向 PB12/PB13
 *   MOT_RR 右后：板2 B 路，PWM=PB1(TIM3_CH4)，方向 PB5/PB6
 */
typedef enum {
    MOT_LF = 0,
    MOT_LR = 1,
    MOT_RF = 2,
    MOT_RR = 3
} motor_id_t;

#define MOTOR_COUNT 4

/* 方向参数：1 = 正转，-1 = 反转，0 = 停止 */
#define MOTOR_DIR_STOP      0
#define MOTOR_DIR_FORWARD   1
#define MOTOR_DIR_BACKWARD  (-1)

void Motor_Init(void);                                      /* 上电待机 + 启动四路 PWM */
void Motor_EnableAll(uint8_t on);                           /* 同时控制两块板 STBY */
void Motor_SetOne(motor_id_t id, int8_t dir, uint8_t duty); /* 单电机：方向 + 占空比 % */
void Motor_StopAll(void);                                   /* 四路停止（滑行） */
void Motor_BrakeAll(void);                                  /* 四路刹车（IN1=IN2=1） */

#endif /* __MOTOR_H__ */
