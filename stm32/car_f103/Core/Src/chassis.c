#include "chassis.h"

/* 运动方向语义（与具体引脚无关） */
typedef enum {
    MOTION_STOP = 0,
    MOTION_FORWARD,
    MOTION_BACKWARD,
    MOTION_LEFT,
    MOTION_RIGHT
} motion_t;

static chassis_state_t s_state       = CHASSIS_DISARMED;
static motion_t        s_motion      = MOTION_STOP;
static uint8_t         s_speed       = MOTOR_DUTY_DEFAULT;  /* 目标速度档 % */
static uint8_t         s_cur_duty    = 0U;                  /* 当前实际输出占空比 %（软启动用） */
static uint32_t        s_last_tick   = 0U;                  /* 上次 Update 时间 */

/* 失联超时保护默认关闭（CFG_USE_CMD_TIMEOUT=0），宏在关闭时为空，避免多余变量告警 */
#if CFG_USE_CMD_TIMEOUT
static uint32_t        s_last_cmd    = 0U;                  /* 上次收到指令时间（超时用） */
#define CHASSIS_TOUCH_CMD()   do { s_last_cmd = HAL_GetTick(); } while (0)
#else
#define CHASSIS_TOUCH_CMD()   do { } while (0)
#endif

/* 按当前运动语义，把方向与占空比下发给四个电机 */
static void apply_motion(uint8_t duty)
{
    int8_t d_lf = MOTOR_DIR_STOP;
    int8_t d_lr = MOTOR_DIR_STOP;
    int8_t d_rf = MOTOR_DIR_STOP;
    int8_t d_rr = MOTOR_DIR_STOP;

    switch (s_motion) {
    case MOTION_FORWARD:
        d_lf = d_lr = d_rf = d_rr = MOTOR_DIR_FORWARD;
        break;
    case MOTION_BACKWARD:
        d_lf = d_lr = d_rf = d_rr = MOTOR_DIR_BACKWARD;
        break;
    case MOTION_LEFT:   /* 原地左转：左侧后退、右侧前进 */
        d_lf = MOTOR_DIR_BACKWARD;
        d_lr = MOTOR_DIR_BACKWARD;
        d_rf = MOTOR_DIR_FORWARD;
        d_rr = MOTOR_DIR_FORWARD;
        break;
    case MOTION_RIGHT:  /* 原地右转：左侧前进、右侧后退 */
        d_lf = MOTOR_DIR_FORWARD;
        d_lr = MOTOR_DIR_FORWARD;
        d_rf = MOTOR_DIR_BACKWARD;
        d_rr = MOTOR_DIR_BACKWARD;
        break;
    default:
        break;
    }

    Motor_SetOne(MOT_LF, d_lf, duty);
    Motor_SetOne(MOT_LR, d_lr, duty);
    Motor_SetOne(MOT_RF, d_rf, duty);
    Motor_SetOne(MOT_RR, d_rr, duty);
}

/* 设置运动方向：只有已使能（IDLE/RUN）才允许，否则忽略 */
static void set_motion(motion_t m)
{
    if ((s_state != CHASSIS_IDLE) && (s_state != CHASSIS_RUN)) {
        return;
    }

    s_motion    = m;
    s_state     = CHASSIS_RUN;
    CHASSIS_TOUCH_CMD();

    /* 先从当前占空比开始输出方向，占空比随后在 Update() 里爬升 */
    apply_motion(s_cur_duty);
}

void Chassis_Init(void)
{
    s_state     = CHASSIS_DISARMED;
    s_motion    = MOTION_STOP;
    s_speed     = MOTOR_DUTY_DEFAULT;
    s_cur_duty  = 0U;
    s_last_tick = HAL_GetTick();
    CHASSIS_TOUCH_CMD();

    Motor_StopAll();
    Motor_EnableAll(0);
}

/* 使能 / 失能 */
void Chassis_Arm(uint8_t on)
{
    if (on) {
        if (s_state == CHASSIS_DISARMED) {
            s_state = CHASSIS_IDLE;
        } else if (s_state == CHASSIS_ESTOP) {
            s_state = CHASSIS_IDLE;     /* 急停后重新 A 解除锁定 */
        }
        s_motion   = MOTION_STOP;
        s_cur_duty = 0U;
        Motor_StopAll();
        Motor_EnableAll(1);
    } else {
        Motor_StopAll();
        Motor_EnableAll(0);
        s_state    = CHASSIS_DISARMED;
        s_motion   = MOTION_STOP;
        s_cur_duty = 0U;
    }
    CHASSIS_TOUCH_CMD();
}

/* 急停：停止 + 失能 + 锁定，必须重新 A 才能恢复 */
void Chassis_EStop(void)
{
    Motor_StopAll();
    Motor_EnableAll(0);
    s_state     = CHASSIS_ESTOP;
    s_motion    = MOTION_STOP;
    s_cur_duty  = 0U;
    CHASSIS_TOUCH_CMD();
}

void Chassis_SetSpeed(uint8_t percent)
{
    if (percent > MOTOR_DUTY_LIMIT) {
        percent = MOTOR_DUTY_LIMIT;
    }
    s_speed    = percent;
    CHASSIS_TOUCH_CMD();
}

void Chassis_Forward(void)
{
    set_motion(MOTION_FORWARD);
}

void Chassis_Backward(void)
{
    set_motion(MOTION_BACKWARD);
}

void Chassis_TurnLeft(void)
{
    set_motion(MOTION_LEFT);
}

void Chassis_TurnRight(void)
{
    set_motion(MOTION_RIGHT);
}

/* 停止（滑行）：运动归零，状态回到 IDLE */
void Chassis_Stop(void)
{
    s_motion   = MOTION_STOP;
    s_cur_duty = 0U;
    Motor_StopAll();
    if (s_state == CHASSIS_RUN) {
        s_state = CHASSIS_IDLE;
    }
    CHASSIS_TOUCH_CMD();
}

/* 刹车：电机绕组短路制动，状态回到 IDLE */
void Chassis_Brake(void)
{
    s_motion   = MOTION_STOP;
    s_cur_duty = 0U;
    Motor_BrakeAll();
    if (s_state == CHASSIS_RUN) {
        s_state = CHASSIS_IDLE;
    }
    CHASSIS_TOUCH_CMD();
}

/* 主循环周期调用：
 * 1) 通信超时保护（可选）
 * 2) 软启动斜坡：每 10ms 调整一次占空比，从当前值爬到目标值 s_speed
 */
void Chassis_Update(void)
{
    uint32_t now = HAL_GetTick();

    if ((now - s_last_tick) < 10U) {
        return;                         /* 10ms 周期 */
    }
    s_last_tick = now;

#if CFG_USE_CMD_TIMEOUT
    if ((s_state == CHASSIS_RUN) && ((now - s_last_cmd) > COMM_TIMEOUT_MS)) {
        /* 超过 COMM_TIMEOUT_MS 没收到任何指令：自动停车并失能 */
        Motor_StopAll();
        Motor_EnableAll(0);
        s_state    = CHASSIS_DISARMED;
        s_motion   = MOTION_STOP;
        s_cur_duty = 0U;
        return;
    }
#endif

    if (s_state != CHASSIS_RUN) {
        return;
    }

    uint8_t target = s_speed;

#if CFG_USE_SOFT_START
    /* 每 10ms 的步进量：MOTOR_SOFT_START_MS 内从 0 爬到目标速度，至少 1% */
    uint8_t step = (uint8_t)((s_speed * 10U + MOTOR_SOFT_START_MS - 1U) / MOTOR_SOFT_START_MS);
    if (step == 0U) {
        step = 1U;
    }

    if (s_cur_duty < target) {
        uint16_t v = (uint16_t)s_cur_duty + step;
        s_cur_duty = (v > target) ? target : (uint8_t)v;
        apply_motion(s_cur_duty);
    } else if (s_cur_duty > target) {
        uint8_t v = (s_cur_duty > step) ? (uint8_t)(s_cur_duty - step) : 0U;
        s_cur_duty = (v < target) ? target : v;
        apply_motion(s_cur_duty);
    }
#else
    if (s_cur_duty != target) {
        s_cur_duty = target;
        apply_motion(s_cur_duty);
    }
#endif
}

chassis_state_t Chassis_GetState(void)
{
    return s_state;
}

uint8_t Chassis_GetSpeed(void)
{
    return s_speed;
}

void Chassis_NotifyCmd(void)
{
    CHASSIS_TOUCH_CMD();
}
