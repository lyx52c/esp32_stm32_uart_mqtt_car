#include "comm_protocol.h"
#include "chassis.h"
#include "motor.h"
#include "bootlog.h"
#include "bsp_config.h"

/* ---------------- 文本输出辅助 ---------------- */

/* 回复形如 "FWD 30%\r\n" */
static void reply(serial_port_t port, const char *tag)
{
    uint8_t spd = Chassis_GetSpeed();

    Serial_SendString(port, tag);
    Serial_SendByte(port, ' ');
    Serial_SendByte(port, (uint8_t)('0' + spd / 10U));
    Serial_SendByte(port, (uint8_t)('0' + spd % 10U));
    Serial_SendString(port, "%\r\n");
}

static void print_uint(serial_port_t port, uint32_t v)
{
    char buf[10];
    int i = 0;

    if (v == 0U) {
        Serial_SendByte(port, '0');
        return;
    }
    while ((v > 0U) && (i < 10)) {
        buf[i++] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    while (i > 0) {
        Serial_SendByte(port, (uint8_t)buf[--i]);
    }
}

static void print_rst_mask(serial_port_t port, uint32_t m)
{
    if (m & BOOT_RST_POR)  { Serial_SendString(port, " POR"); }
    if (m & BOOT_RST_PIN)  { Serial_SendString(port, " PIN"); }
    if (m & BOOT_RST_SOFT) { Serial_SendString(port, " SOFT"); }
    if (m & BOOT_RST_IWDG) { Serial_SendString(port, " IWDG"); }
    if (m & BOOT_RST_WWDG) { Serial_SendString(port, " WWDG"); }
    if (m & BOOT_RST_LPWR) { Serial_SendString(port, " LPWR"); }
}

/* 单电机依次测试：用于验证接线和转向。
 * 注意：这里用了 HAL_Delay，只能在主循环上下文执行（本函数由 Comm_Poll 调用），
 *       千万不要放进串口中断回调里（SysTick 抢不过中断会死锁）。
 */
static void motor_test_sequence(serial_port_t port)
{
    static const char *name[MOTOR_COUNT] = { "LF ", "LR ", "RF ", "RR " };

    Chassis_Arm(0);              /* 先把状态机置为失能、电机停止 */
    Motor_EnableAll(1);          /* 手动使能，开始逐个测试 */

    for (uint8_t i = 0U; i < MOTOR_COUNT; i++) {
        Serial_SendString(port, "TEST ");
        Serial_SendString(port, name[i]);
        Motor_SetOne((motor_id_t)i, MOTOR_DIR_FORWARD, MOTOR_DUTY_DEFAULT);
        HAL_Delay(1000U);
        Motor_SetOne((motor_id_t)i, MOTOR_DIR_STOP, 0U);
        HAL_Delay(300U);
    }

    Motor_StopAll();
    Motor_EnableAll(0);
    Chassis_Arm(0);              /* 状态机同步回 DISARMED */
    Serial_SendString(port, "TEST DONE\r\n");
}

/* 是否处于可运动状态（已使能） */
static uint8_t chassis_can_move(void)
{
    chassis_state_t st = Chassis_GetState();
    return ((st == CHASSIS_IDLE) || (st == CHASSIS_RUN)) ? 1U : 0U;
}

/* ---------------- 单字节指令解析 ---------------- */
static void process_byte(serial_port_t port, uint8_t c)
{
    Chassis_NotifyCmd();         /* 刷新超时计时 */

    switch (c) {
    case 'A':
        Chassis_Arm(1);
        reply(port, "ARM");
        break;

    case 'D':
        Chassis_Arm(0);
        reply(port, "DISARM");
        break;

    case 'E':
        Chassis_EStop();
        Serial_SendString(port, "ESTOP\r\n");
        break;

    case 'F':
        if (chassis_can_move()) {
            Chassis_Forward();
            reply(port, "FWD");
        } else {
            Serial_SendString(port, "DISARMED\r\n");
        }
        break;

    case 'B':
        if (chassis_can_move()) {
            Chassis_Backward();
            reply(port, "BACK");
        } else {
            Serial_SendString(port, "DISARMED\r\n");
        }
        break;

    case 'L':
        if (chassis_can_move()) {
            Chassis_TurnLeft();
            reply(port, "LEFT");
        } else {
            Serial_SendString(port, "DISARMED\r\n");
        }
        break;

    case 'R':
        if (chassis_can_move()) {
            Chassis_TurnRight();
            reply(port, "RIGHT");
        } else {
            Serial_SendString(port, "DISARMED\r\n");
        }
        break;

    case 'S':
        Chassis_Stop();
        reply(port, "STOP");
        break;

    case 'X':
        Chassis_Brake();
        reply(port, "BRAKE");
        break;

    case 'T':
        motor_test_sequence(port);
        break;

    case 'H':
        Serial_SendString(port, "OK\r\n");
        break;

    case '1': case '2': case '3': case '4':
    case '5': case '6': case '7':
        Chassis_SetSpeed((uint8_t)((c - '0') * 10U));
        reply(port, "SPEED");
        break;

    case '0':
        Chassis_SetSpeed(0U);
        Chassis_Stop();
        reply(port, "STOP");
        break;

    default:
        /* 忽略换行、空格等无效字符 */
        break;
    }
}

/* 开机初始化：打印启动日志行 + READY */
void Comm_Init(void)
{
    Serial_SendString(SERIAL_DEBUG, "BOOT #");
    print_uint(SERIAL_DEBUG, BootLog_Count());
    Serial_SendString(SERIAL_DEBUG, " RST:");
    print_rst_mask(SERIAL_DEBUG, BootLog_LastReset());
    Serial_SendString(SERIAL_DEBUG, " PREV:");
    print_rst_mask(SERIAL_DEBUG, BootLog_PrevReset());
    Serial_SendString(SERIAL_DEBUG, "\r\n");

    Serial_SendString(SERIAL_DEBUG, "STM32 CAR READY\r\n");
}

/* 主循环调用：把所有已到达的字节取出来解析 */
void Comm_Poll(void)
{
    int c;

    while ((c = Serial_ReadByte(SERIAL_DEBUG)) >= 0) {
        process_byte(SERIAL_DEBUG, (uint8_t)c);
    }

#if CFG_USE_LINK_UART
    while ((c = Serial_ReadByte(SERIAL_LINK)) >= 0) {
        process_byte(SERIAL_LINK, (uint8_t)c);
    }
#endif
}
