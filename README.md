# STM32 四驱小车 · v1.0

基于 **STM32F103C8T6 + 两块 TB6612** 的四轮驱动智能小车（一期：有线串口控制；二期规划 ESP32 蓝牙/WiFi 透传 + 手机 APK）。

> 当前版本 **v1.0**：四电机驱动、串口指令控制、软启动、底盘状态机、Flash 启动日志均已实现，Keil MDK 编译 0 Error / 0 Warning。

---

## 功能概览

- 四轮独立驱动：板1 管前轮（A 左前、B 右前），板2 管后轮（A 左后、B 右后）
- 运动控制：前进 / 后退 / 原地左转 / 原地右转 / 停止 / 刹车
- 速度 10%~70% 可调（PWM 上限 70%，保护额定 6V 的 TT 电机）
- 软启动：起步 300ms 斜坡，降低启动电流冲击
- 状态机：`DISARMED / IDLE / RUN / ESTOP`，上电默认失能（STBY 低）
- USART1 单字符指令控制（115200 8N1）
- Flash 启动日志：记录开机次数与复位原因（`BOOT #n RST:... PREV:...`）

## 硬件组成

| 类别 | 物料 |
|---|---|
| 主控 | STM32F103C8T6 最小系统板（HSE 8MHz，72MHz） |
| 驱动 | TB6612 × 2（板1 前轮 / 板2 后轮） |
| 电机 | TT-130 直条减速电机 × 4（1:48，6V） |
| 电源 | 7.4V 2S 2600mAh 锂电池 → KCD4 船型开关 → 分线点 → TB6612 VM / DCP3512 |
| 降压 | DCP3512（OUT1 = 5.0V → STM32 5V 脚） |
| 调试 | USB-TTL（CH340，USART1 PA9/PA10） |
| 烧录 | ST-Link（SWD PA13/PA14） |
| 底盘 | 4WD 亚克力底盘 |

## 引脚分配

| 功能 | STM32 引脚 | 接到 |
|---|---|---|
| 左前 PWM | PA6（TIM3_CH1） | 板1 PWMA |
| 右前 PWM | PA7（TIM3_CH2） | 板1 PWMB |
| 左后 PWM | PB0（TIM3_CH3） | 板2 PWMA |
| 右后 PWM | PB1（TIM3_CH4） | 板2 PWMB |
| 左前方向 | PB8 / PB9 | 板1 AIN1 / AIN2 |
| 右前方向 | PB12 / PB13 | 板1 BIN1 / BIN2 |
| 左后方向 | PB14 / PB15 | 板2 AIN1 / AIN2 |
| 右后方向 | PB5 / PB6 | 板2 BIN1 / BIN2 |
| 前轮板使能 STBY | PA8 | 板1 STBY |
| 后轮板使能 STBY | PA11 | 板2 STBY |
| 调试串口 | PA9 / PA10（USART1） | USB-TTL（交叉 + GND） |
| ESP32 串口（二期） | PA2 / PA3（USART2） | ESP32 预留 |
| 烧录 | PA13 / PA14 | ST-Link SWD |

> 完整接线图（电源图、开关特写、物理电路原理图、信号图、摆放图）见：  
> [文档/电路原理图/小车接线图.html](文档/电路原理图/小车接线图.html)

## 代码结构

工程位于 `stm32/car_f103/`（CubeMX + HAL + Keil MDK）：

```
Core/
├── Inc/
│   ├── bsp_config.h       # 配置单点：引脚、限幅、软启动、功能开关
│   ├── app_main.h         # 应用层入口
│   ├── serial_port.h      # 串口收发封装（USART1/2）
│   ├── motor.h            # 单电机底层驱动
│   ├── chassis.h          # 底盘运动控制 / 状态机 / 软启动
│   ├── comm_protocol.h    # 串口指令协议
│   └── bootlog.h          # Flash 启动日志
└── Src/  对应 .c 文件
```

模块依赖：`comm_protocol` → `chassis` → `motor` → HAL；`serial_port` 提供字节收发；`app_main` 负责初始化顺序与主循环调度。

## 串口指令（USART1，115200 8N1）

| 指令 | 作用 | 回复 |
|---|---|---|
| `A` / `D` | 使能 / 失能 | `ARM 30%` / `DISARM 30%` |
| `E` | 急停（停止+失能+锁定） | `ESTOP` |
| `F` / `B` | 前进 / 后退 | `FWD 30%` / `BACK 30%` |
| `L` / `R` | 原地左转 / 右转 | `LEFT 30%` / `RIGHT 30%` |
| `S` / `X` | 停止（滑行）/ 刹车 | `STOP 30%` / `BRAKE 30%` |
| `1`~`7` | 速度 10%~70% | `SPEED 50%` |
| `0` | 速度 0 并停止 | `STOP 00%` |
| `T` | 单电机自检（LF→LR→RF→RR 各 1s） | `TEST LF` … `TEST DONE` |
| `H` | 握手 | `OK` |

> 注意：未使能时发 `F/B/L/R` 会回复 `DISARMED`，需先发 `A`。`T` 自检结束自动失能。

## 编译与烧录

1. 用 Keil MDK 打开 `stm32/car_f103/MDK-ARM/car_f103.uvprojx`
2. 编译（应 0 Error / 0 Warning）
3. ST-Link 接 SWDIO / SWCLK / GND，Download 烧录
4. USB-TTL 接 PA9→RXD、PA10→TXD、GND→GND，串口助手 115200 文本模式
5. 上电应看到：
   ```
   BOOT #n RST: POR PIN PREV: ...
   STM32 CAR READY
   ```

## 已知问题与注意事项

- 带载（落地加载）时可能因电池电压跌落导致 STM32 掉电复位（日志 `BOOT #` 连续增加、`RST: POR PIN`）；需保证电池电量充足、供电节点接触良好，必要时在 7.4V 总线并 470~1000µF 电容，并启用软启动。
- 串口号随 USB-TTL 插拔变化，以设备管理器为准。
- 某轮转向反了优先改 `motor.c` 的 `invert` 表（前轮 -1、后轮 +1 为实测结果），不要拆线。

## 文档

- [交接文档.md](交接文档.md) —— 项目进度、踩坑记录（FAQ）、待办
- [文档/STM32代码框架规划.md](文档/STM32代码框架规划.md) —— 模块划分与接口规划
- [文档/电路原理图/小车接线图.html](文档/电路原理图/小车接线图.html) —— 接线图（浏览器打开）

## 版本记录

- **v1.0**（2026-12-29）：首个可运行版本——四电机驱动、串口指令、软启动、状态机、Flash 启动日志、模块化代码框架、接线图与交接文档。
