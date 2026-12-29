# STM32 四驱小车 · 代码框架规划

> 目的：把当前写在一起的电机驱动 / 串口协议 / 启动日志拆成清晰模块，方便自己重写、后续加 ESP32 与传感器。
> 当前工程：`stm32/car_f103/`（CubeMX + HAL + Keil MDK），已跑通：四轮自检、前进/后退/转向、串口指令、Flash 启动日志。

---

## 1. 设计原则

1. **分层**：应用层（运动指令）→ 服务层（电机、底盘、通信）→ 底层（HAL / CubeMX）。上层可以调下层，下层不反向依赖上层。
2. **中断只做最小事**：串口中断里只把收到的字节放进环形缓冲，解析与动作全部放主循环（之前的 `HAL_Delay` 卡死坑就出在中断里做业务）。
3. **单配置点**：引脚、限幅、超时等参数集中在 `bsp_config.h`，换引脚/改限幅只改一处。
4. **安全默认**：上电 STBY 低（待机）、占空比上限 70%、急停立即失能、软启动防冲击、通信超时可自动停车。
5. **每个模块提供 `Xxx_Init()` / `Xxx_Poll()` / `Xxx_Update()`**，由 `app_main.c` 统一调度，不在模块内部写死主循环。

---

## 2. 目录与文件规划

```
stm32/car_f103/Core/
├── Inc/
│   ├── main.h / stm32f1xx_hal_conf.h / stm32f1xx_it.h   # CubeMX 生成，不改业务
│   ├── bsp_config.h        # 【新增】引脚、参数集中定义
│   ├── app_main.h          # 【新增】应用层入口
│   ├── serial_port.h       # 【新增】串口收发封装（USART1 调试 / USART2 ESP32）
│   ├── motor.h             # 【重构】单电机底层驱动
│   ├── chassis.h           # 【新增】运动控制（差速/软启动/状态机）
│   ├── comm_protocol.h     # 【重构】指令解析（替代原 protocol.h）
│   ├── bootlog.h           # 【保留】Flash 启动日志
│   ├── ultrasonic.h        # 【预留】超声波
│   ├── tracking.h          # 【预留】四路循迹
│   ├── servo.h             # 【预留】舵机
│   └── radar.h             # 【预留】雷达（USART3）
└── Src/
    ├── main.c              # CubeMX 生成：只做 HAL/外设初始化 + App_Init + while(App_Loop)
    ├── app_main.c          # 模块初始化顺序、主循环调度
    ├── serial_port.c
    ├── motor.c
    ├── chassis.c
    ├── comm_protocol.c
    ├── bootlog.c
    └── (预留传感器 .c)
```

> 旧文件 `motor.c/h`、`protocol.c/h` 可以作为实现参考，按本规划重写；`bootlog.c/h` 可直接保留。

---

## 3. 模块划分与依赖

```
                 ┌──────────────┐
                 │   main.c     │  CubeMX：时钟 / GPIO / TIM3 / USART1·2
                 └──────┬───────┘
                        │ App_Init() / App_Loop()
                 ┌──────▼───────┐
                 │  app_main.c  │  调度：Comm_Poll → Chassis_Update
                 └──┬───────┬───┘
            ┌───────▼┐    ┌▼──────────┐
            │  comm  │    │  chassis  │  状态机、差速、软启动、超时保护
            │protocol│    └────┬──────┘
            └───┬────┘         │
                │ 调用 motor   │
          ┌─────▼────┐    ┌────▼────┐
          │serial_port│   │  motor  │  单路 PWM/方向/STBY
          └─────┬────┘    └────┬────┘
                │             │
          ┌─────▼─────────────▼────┐
          │ HAL / TIM3 / USART1·2  │
          └────────────────────────┘
                 bootlog：独立模块，开机调用一次
```

| 模块 | 职责 | 依赖 | 不允许做 |
|---|---|---|---|
| `bsp_config.h` | 引脚宏、限幅、超时、模块使能开关 | 无 | 放函数实现 |
| `serial_port` | 串口初始化、收发环形缓冲、字节投递 | HAL UART | 解析指令 |
| `motor` | 单电机方向/占空比/使能、invert 表、占空比换算 | HAL TIM/GPIO、bsp_config | 决定"前进/转向"组合 |
| `chassis` | 运动语义（前进/后退/左转/右转/停/刹）、速度档、软启动斜坡、状态机、通信超时停车 | motor、bsp_config | 直接碰寄存器/USART |
| `comm_protocol` | 读字节、解析单字符指令、回显、调用 chassis/motor | serial_port、chassis、motor | 阻塞延时、直接操作 GPIO |
| `bootlog` | Flash 记录开机次数/复位原因，开机打印 | HAL FLASH/RCC | 高频写 Flash |
| `app_main` | 按顺序初始化、主循环调度 | 全部 | 写具体业务逻辑 |

---

## 4. 各模块接口设计

### 4.1 bsp_config.h（配置单点）

```c
#ifndef __BSP_CONFIG_H__
#define __BSP_CONFIG_H__

#include "main.h"

/* ---------- 驱动板使能 STBY ---------- */
#define STBY_F_PORT        GPIOA
#define STBY_F_PIN         GPIO_PIN_8    /* 板1：前轮 */
#define STBY_R_PORT        GPIOA
#define STBY_R_PIN         GPIO_PIN_11   /* 板2：后轮 */

/* ---------- 参数 ---------- */
#define MOTOR_DUTY_LIMIT    70U   /* 全局占空比上限 %（保护 6V 电机） */
#define MOTOR_DUTY_DEFAULT  30U   /* 默认速度档 % */
#define MOTOR_SOFT_START_MS 300U  /* 软启动斜坡时间 ms */
#define COMM_TIMEOUT_MS     500U  /* 遥控模式下无指令自动停车时间 ms（调试串口可关） */

/* ---------- 功能开关 ---------- */
#define CFG_USE_SOFT_START  1
#define CFG_USE_CMD_TIMEOUT 0     /* 一期有线调试置 0，接 ESP32 后改 1 */

#endif
```

### 4.2 serial_port.h（串口收发）

```c
#ifndef __SERIAL_PORT_H__
#define __SERIAL_PORT_H__

#include "main.h"

typedef enum {
    SERIAL_DEBUG = 0,   /* USART1：USB-TTL 调试 */
    SERIAL_LINK  = 1,   /* USART2：ESP32 通信（二期） */
    SERIAL_PORT_NUM
} serial_port_t;

void     Serial_Init(void);
int      Serial_ReadByte(serial_port_t port);   /* 有数据返回 0~255，无数据返回 -1 */
void     Serial_SendByte(serial_port_t port, uint8_t c);
void     Serial_SendString(serial_port_t port, const char *s);

#endif
```

要点：
- 每个口一个 64 字节环形缓冲；`HAL_UART_RxCpltCallback` 里只入队 + 重开接收。
- `Serial_SendString` 用 `HAL_UART_Transmit` 阻塞发送即可（主循环调用）。
- USART2 如果在 CubeMX 里启用了中断，需要 `stm32f1xx_it.c` 里有 `USART2_IRQHandler`（CubeMX 勾选 USART2 global interrupt 会自动生成）。

### 4.3 motor.h（单电机底层）

```c
#ifndef __MOTOR_H__
#define __MOTOR_H__

#include "bsp_config.h"

typedef enum {
    MOT_LF = 0,   /* 左前：板1 A 路，PA6(CH1)，PB8/PB9，invert=-1 */
    MOT_LR = 1,   /* 左后：板2 A 路，PB0(CH3)，PB14/PB15，invert=+1 */
    MOT_RF = 2,   /* 右前：板1 B 路，PA7(CH2)，PB12/PB13，invert=-1 */
    MOT_RR = 3    /* 右后：板2 B 路，PB1(CH4)，PB5/PB6，invert=+1 */
} motor_id_t;

#define MOTOR_COUNT 4

void    Motor_Init(void);
void    Motor_EnableAll(uint8_t on);            /* 两块板 STBY 一起控制 */
void    Motor_SetOne(motor_id_t id, int8_t dir, uint8_t duty);  /* dir: 1/-1/0 */
void    Motor_StopAll(void);                    /* 四路方向全 0 */
void    Motor_BrakeAll(void);                   /* IN1=IN2=1 制动 */
uint8_t Motor_GetDuty(void);                    /* 当前速度档 % */
void    Motor_SetDutyLimit(uint8_t percent);    /* 可选：运行时改上限 */

#endif
```

要点：
- `s_motor[]` 配置表：引脚/通道/`invert`（**前轮 -1、后轮 +1 是实测结果**）。
- `duty_to_compare()`：PSC=71、ARR=999 → 1kHz，`compare = duty * 1000 / 100`。
- 所有函数主循环上下文调用，不要在中断里调用。

### 4.4 chassis.h（运动控制层）

```c
#ifndef __CHASSIS_H__
#define __CHASSIS_H__

#include "motor.h"

typedef enum {
    CHASSIS_DISARMED = 0,  /* 失能：STBY 低，电机不转 */
    CHASSIS_IDLE,          /* 使能但速度为 0 */
    CHASSIS_RUN,           /* 运动中 */
    CHASSIS_ESTOP          /* 急停后锁定：必须重新 A 才可恢复 */
} chassis_state_t;

void            Chassis_Init(void);
void            Chassis_Update(void);       /* 主循环周期调用：软启动斜坡、超时 */

void            Chassis_Arm(uint8_t on);
void            Chassis_EStop(void);
void            Chassis_SetSpeed(uint8_t percent);  /* 10~70 */

void            Chassis_Forward(void);
void            Chassis_Backward(void);
void            Chassis_TurnLeft(void);
void            Chassis_TurnRight(void);
void            Chassis_Stop(void);
void            Chassis_Brake(void);

chassis_state_t Chassis_GetState(void);
uint8_t         Chassis_GetSpeed(void);

/* 供 comm_protocol 判断超时用 */
void            Chassis_NotifyCmd(void);

#endif
```

要点：
- **软启动**：维护 `s_cur_duty` 与 `s_target_duty`，`Chassis_Update()` 每 10ms 递增一步，`MOTOR_SOFT_START_MS` 内从当前值爬到目标值，避免起步把电源拉垮（当前 debug 的掉电复位的缓解手段）。
- **通信超时**：`CFG_USE_CMD_TIMEOUT=1` 时，超过 `COMM_TIMEOUT_MS` 没收到任何指令 → 自动 `Chassis_Stop()` + 失能（接 ESP32 后打开）。
- **状态机**：

| 当前状态 | 事件 | 动作 | 新状态 |
|---|---|---|---|
| DISARMED | `A` | Motor_EnableAll(1) | IDLE |
| IDLE/RUN | `F/B/L/R` | 设方向，进入软启动 | RUN |
| RUN | `S` | 目标速度 0 | IDLE |
| 任意 | `D`/`E` | 停止 + STBY 低 | DISARMED / ESTOP |
| ESTOP | `A` | 重新使能、清急停 | IDLE |

### 4.5 comm_protocol.h（指令解析）

```c
#ifndef __COMM_PROTOCOL_H__
#define __COMM_PROTOCOL_H__

#include "serial_port.h"

void Comm_Init(void);
void Comm_Poll(void);   /* 主循环调用：从串口取字节 → 解析 → 回复 */

#endif
```

建议结构：
- `Comm_ProcessByte(serial_port_t port, uint8_t c)` 内部处理指令；
- 调试口（`SERIAL_DEBUG`）与 ESP32 口（`SERIAL_LINK`）**共用同一套单字符指令**，回复发回来源端口；
- 解析只做"字符 → 调 chassis/motor API → 回文本"，不含延时。

指令表（沿用现有，可扩展）：

| 指令 | 动作 | 回复 |
|---|---|---|
| `A` / `D` | 使能 / 失能 | `ARM 30%` / `DISARM 30%` |
| `E` | 急停（停 + 失能 + 锁定） | `ESTOP` |
| `F` / `B` | 前进 / 后退（软启动） | `FWD 30%` / `BACK 30%` |
| `L` / `R` | 原地左转 / 右转 | `LEFT 30%` / `RIGHT 30%` |
| `S` / `X` | 滑行停 / 刹车 | `STOP 30%` / `BRAKE 30%` |
| `1`~`7` | 速度 10%~70% | `SPEED 50%` |
| `0` | 速度 0 并停止 | `STOP 00%` |
| `T` | 单电机自检（LF→LR→RF→RR 各 1s，30%） | `TEST LF` … `TEST DONE` |
| `H` | 握手 | `OK` |

### 4.6 bootlog.h（保留）

```c
void     BootLog_Init(void);
uint32_t BootLog_Count(void);
uint32_t BootLog_LastReset(void);
uint32_t BootLog_PrevReset(void);
```

开机由 `comm_protocol` 或 `app_main` 打印：`BOOT #n RST:... PREV:...`。

### 4.7 预留传感器模块（接口先想好，暂不实现）

| 文件 | 引脚 | 接口草案 |
|---|---|---|
| `ultrasonic.h` | Trigger PA1 / Echo PA4（Echo 需分压） | `void Ultrasonic_Init(void); uint16_t Ultrasonic_GetDistance_cm(void);` |
| `tracking.h` | PA0 / PA5 / PB3 / PB4（PB3/PB4 需关 JTAG） | `void Tracking_Init(void); uint8_t Tracking_ReadMask(void);` |
| `servo.h` | PB7（TIM4_CH2） | `void Servo_Init(void); void Servo_SetAngle(uint8_t deg);` |
| `radar.h` | PB10/PB11（USART3） | `void Radar_Init(void); void Radar_Poll(void);` |

---

## 5. 初始化顺序与主循环

```c
/* main.c —— CubeMX 生成部分保持，只改 USER CODE 段 */
int main(void)
{
    HAL_Init();
    SystemClock_Config();          /* HSE 8M × 9 = 72MHz */
    MX_GPIO_Init();
    MX_TIM3_Init();                /* PSC 71, ARR 999, CH1~4 PWM */
    MX_USART1_UART_Init();         /* 115200 调试 */
    MX_USART2_UART_Init();         /* 115200 ESP32 */

    /* USER CODE BEGIN 2 */
    BootLog_Init();                /* 1. 先读复位原因、Flash 计数 */
    App_Init();                    /* 2. 电机→串口→协议→底盘 */
    /* USER CODE END 2 */

    while (1) {
        App_Loop();                /* 3. Comm_Poll + Chassis_Update */
    }
}
```

`App_Init()` 内部顺序（**顺序不能乱**）：
1. `Motor_Init()` —— STBY 低、方向全 0、PWM 归零、启动 TIM3 四路 PWM
2. `Serial_Init()` —— 开 USART1/2 接收中断
3. `Comm_Init()` —— 打印 `BOOT #...` 和 `STM32 CAR READY`
4. `Chassis_Init()` —— 状态机初始化到 `DISARMED`

`App_Loop()`：
```c
void App_Loop(void)
{
    Comm_Poll();        /* 非阻塞：有字节就解析 */
    Chassis_Update();   /* 软启动斜坡 / 超时判断，内部用 HAL_GetTick 计时 */
}
```

---

## 6. 中断与实时性规则

| 规则 | 说明 |
|---|---|
| ISR 只收字节 | `HAL_UART_RxCpltCallback` → 入环形缓冲 → 重开 `HAL_UART_Receive_IT`；**禁止** `HAL_Delay`、禁止调用 `Chassis_*`/发送字符串 |
| 主循环解析 | `Comm_Poll()` 取字节 → `Chassis_*` → 同步回消息 |
| 优先级 | USART1/2 NVIC 默认即可，SysTick 保持 0x0F；不要调高 USART 优先级到比 SysTick 还高后再在回调里耽误时间 |
| 阻塞发送 | 回复字符串 ≤ 20 字节，115200 下约 2ms，主循环阻塞可接受 |
| 软启动时基 | `Chassis_Update()` 用 `HAL_GetTick()` 做 10ms 步进，不依赖阻塞延时 |

---

## 7. 你自己写代码的顺序（每步都有可测结果）

| 步骤 | 写什么 | 验收方式 |
|---|---|---|
| 1 | `bsp_config.h` + `serial_port.c/h` | 串口发 `H` 能回 `OK`（先用简单 echo 测试），`STM32 CAR READY` 能打印 |
| 2 | `motor.c/h`（照现有实现迁移/重写） | 发 `T` 四个轮子按 LF→LR→RF→RR 依次转 1s |
| 3 | `chassis.c/h`（含软启动、状态机） | `A`+`F` 四轮前进且起步柔和；`L`/`R` 左右成对；`E` 即刻停且 STBY 低 |
| 4 | `comm_protocol.c/h`（把指令从旧 protocol.c 迁到新框架） | 指令表逐条验证回复正确 |
| 5 | `bootlog.c/h`（从现工程迁入）+ 开机打印 | 每次复位 `BOOT #n` +1，拔串口测试可查历史 |
| 6 | `app_main.c/h` 把上面串起来，清理旧 protocol.c/motor.c 引用 | Keil 编译 0 Error / 0 Warning，整机回归一遍 |
| 7 | 预留传感器（后续） | 单独模块、单独测试，不影响已有指令 |

每完成一步：Keil 编译 → 烧录 → 串口助手（COM 号以设备管理器为准，115200 文本模式）验证 → 打勾。

---

## 8. 与现有代码的对应关系

| 现有 | 新框架 | 说明 |
|---|---|---|
| `motor.c/h` | `motor.c/h` | 映射表/invert 已有实测结论，可直接沿用；去掉 `MOTOR_DIR_*` 宏或保留都可以 |
| `protocol.c/h` | `comm_protocol.c/h` + `serial_port.c/h` | 拆成"收发"和"解析"两层；中断里只入缓冲（现有已是环形缓冲 + `Protocol_Poll`，可平移） |
| `bootlog.c/h` | `bootlog.c/h` | 原样保留 |
| `main.c` 的 USER CODE 2/3 | `app_main.c/h` | 把初始化与 `while` 调度抽出去 |
| `protocol.c` 中 `log_reset_cause` | `bootlog.c` + 开机打印 | 已合并到 `BOOT #n RST:...` 打印里 |

---

## 9. 已踩过的坑（写代码时记住）

1. **中断里禁用 `HAL_Delay`**：SysTick 无法抢占中断，`uwTick` 不涨会死锁（之前 `T` 只打印 `TEST LF` 就卡死、电机一直转就是这个）。
2. **串口号会变**：USB-TTL 重新插拔后 COM 号可能从 6 变 3，以设备管理器/拔插法为准。
3. **方向反转优先改 `invert`**：前轮板1 两路 `invert=-1`，后轮板2 两路 `invert=+1`（实测）；不要靠拆线。
4. **电源跌落会触发复位**：日志 `BOOT #n RST: POR PIN` 连续跳就是掉电复位，不是代码死机；软启动只能缓解，根治在电池/供电/电容。
5. **STBY 上电默认低**：`MX_GPIO_Init` 里 PA8/PA11 初始电平 Low，`Motor_Init` 里再显式 `Motor_EnableAll(0)`。
