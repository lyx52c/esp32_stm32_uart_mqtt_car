#include "motor.h"

extern TIM_HandleTypeDef htim3;   /* CubeMX 在 main.c 里定义，TIM3 四路 PWM */

/* ============================================================
 * TIM3 参数（与 CubeMX 一致）：PSC = 71，ARR = 999
 *   PWM 频率 = 72MHz / 72 / 1000 = 1kHz
 *   占空比换算：compare = duty% × (ARR + 1) / 100 = duty × 10
 * ============================================================ */
#define PWM_ARR  999U

/* 单路电机配置表 */
typedef struct {
    GPIO_TypeDef *in1_port;
    uint16_t      in1_pin;
    GPIO_TypeDef *in2_port;
    uint16_t      in2_pin;
    uint32_t      tim_ch;   /* TIM3 通道 */
    int8_t        invert;   /* 方向取反标志：前轮 -1、后轮 +1（实测结果） */
} MotorCfg_t;

/* 实测接线与方向：
 *   LF / RF 在板1（前轮），invert = -1
 *   LR / RR 在板2（后轮），invert = +1
 * 某轮转向反了只改对应行的 invert，不用拆线
 */
static const MotorCfg_t s_motor[MOTOR_COUNT] = {
    /* MOT_LF 左前：板1 A 路 */ { GPIOB, GPIO_PIN_8,  GPIOB, GPIO_PIN_9,  TIM_CHANNEL_1, -1 },
    /* MOT_LR 左后：板2 A 路 */ { GPIOB, GPIO_PIN_14, GPIOB, GPIO_PIN_15, TIM_CHANNEL_3,  1 },
    /* MOT_RF 右前：板1 B 路 */ { GPIOB, GPIO_PIN_12, GPIOB, GPIO_PIN_13, TIM_CHANNEL_2, -1 },
    /* MOT_RR 右后：板2 B 路 */ { GPIOB, GPIO_PIN_5,  GPIOB, GPIO_PIN_6,  TIM_CHANNEL_4,  1 },
};

/* 占空比（%）→ 比较寄存器值，统一受 MOTOR_DUTY_LIMIT 限制 */
static uint32_t duty_to_compare(uint8_t duty)
{
    if (duty > MOTOR_DUTY_LIMIT) {
        duty = MOTOR_DUTY_LIMIT;
    }
    return (uint32_t)duty * (PWM_ARR + 1U) / 100U;
}

void Motor_Init(void)
{
    /* 1. 先把两块驱动板置于待机（STBY 低），防止上电瞬间抽车 */
    Motor_EnableAll(0);

    /* 2. 方向脚全部清零，PWM 占空比清零 */
    for (uint8_t i = 0U; i < MOTOR_COUNT; i++) {
        HAL_GPIO_WritePin(s_motor[i].in1_port, s_motor[i].in1_pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(s_motor[i].in2_port, s_motor[i].in2_pin, GPIO_PIN_RESET);
        __HAL_TIM_SET_COMPARE(&htim3, s_motor[i].tim_ch, 0U);
    }

    /* 3. 启动 TIM3 四个通道的 PWM 输出 */
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_4);
}

/* 同时控制两块板的使能脚：PA8（前轮板1）、PA11（后轮板2） */
void Motor_EnableAll(uint8_t on)
{
    GPIO_PinState st = on ? GPIO_PIN_SET : GPIO_PIN_RESET;
    HAL_GPIO_WritePin(STBY_F_PORT, STBY_F_PIN, st);
    HAL_GPIO_WritePin(STBY_R_PORT, STBY_R_PIN, st);
}

/* 单电机控制：id 选择电机，dir = 1/-1/0，duty = 0~70% */
void Motor_SetOne(motor_id_t id, int8_t dir, uint8_t duty)
{
    if (id >= MOTOR_COUNT) {
        return;
    }

    const MotorCfg_t *m = &s_motor[id];
    dir = (int8_t)(dir * m->invert);   /* 按 invert 表修正正反转 */

    if (dir > 0) {
        /* 正转：IN1 = 高，IN2 = 低 */
        HAL_GPIO_WritePin(m->in1_port, m->in1_pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(m->in2_port, m->in2_pin, GPIO_PIN_RESET);
    } else if (dir < 0) {
        /* 反转：IN1 = 低，IN2 = 高 */
        HAL_GPIO_WritePin(m->in1_port, m->in1_pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(m->in2_port, m->in2_pin, GPIO_PIN_SET);
    } else {
        /* 停止：IN1 = IN2 = 低 */
        HAL_GPIO_WritePin(m->in1_port, m->in1_pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(m->in2_port, m->in2_pin, GPIO_PIN_RESET);
        duty = 0U;
    }

    __HAL_TIM_SET_COMPARE(&htim3, m->tim_ch, duty_to_compare(duty));
}

/* 四路停止（方向全 0，电机自由滑行） */
void Motor_StopAll(void)
{
    for (uint8_t i = 0U; i < MOTOR_COUNT; i++) {
        Motor_SetOne((motor_id_t)i, MOTOR_DIR_STOP, 0U);
    }
}

/* 四路刹车：IN1 = IN2 = 高，占空比 0（电机绕组短路制动） */
void Motor_BrakeAll(void)
{
    for (uint8_t i = 0U; i < MOTOR_COUNT; i++) {
        HAL_GPIO_WritePin(s_motor[i].in1_port, s_motor[i].in1_pin, GPIO_PIN_SET);
        HAL_GPIO_WritePin(s_motor[i].in2_port, s_motor[i].in2_pin, GPIO_PIN_SET);
        __HAL_TIM_SET_COMPARE(&htim3, s_motor[i].tim_ch, 0U);
    }
}
