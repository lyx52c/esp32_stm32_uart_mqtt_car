<div align="center">

# 🚗 STM32 四驱智能小车

**STM32F103C8T6 + 双 TB6612 · 四轮独立驱动 · 串口控制 · 二期接入 ESP32 无线遥控**

![version](https://img.shields.io/badge/version-v1.0-0f9d58?style=for-the-badge)
![MCU](https://img.shields.io/badge/MCU-STM32F103C8T6-3467c9?style=for-the-badge)
![IDE](https://img.shields.io/badge/IDE-Keil%20MDK%20V5-orange?style=for-the-badge)
![HAL](https://img.shields.io/badge/Driver-STM32%20HAL-blueviolet?style=for-the-badge)
![Build](https://img.shields.io/badge/build-passing-brightgreen?style=for-the-badge)
![UART](https://img.shields.io/badge/control-USART1%20115200-lightgrey?style=for-the-badge)

</div>

---

## 📖 目录

- [项目简介](#-项目简介)
- [系统架构](#-系统架构)
- [功能特性](#-功能特性)
- [硬件组成](#-硬件组成)
- [引脚分配](#-引脚分配)
- [代码结构](#-代码结构)
- [串口指令](#-串口指令)
- [快速开始](#-快速开始)
- [接线图](#-接线图)
- [已知问题与注意事项](#-已知问题与注意事项)
- [文档](#-文档)
- [版本记录](#-版本记录)
- [后续规划](#-后续规划)

## ✨ 项目简介

本项目是一个基于 **STM32F103C8T6 + 两块 TB6612** 的四驱智能小车。一期通过 USB-TTL 串口发送单字符指令控制四个 TT 减速电机（前进 / 后退 / 原地转向 / 调速）；二期通过 ESP32 做蓝牙 / WiFi 透传，三期用手机 APK / 小程序遥控。

> 当前版本 **v1.0**：驱动、协议、软启动、状态机、启动日志全部完成，Keil MDK 编译 **0 Error / 0 Warning**。

## 🧭 系统架构

![系统架构图](文档/电路原理图/系统架构图.svg)

- **控制链路**：手机 APK / 小程序 →（BLE / WiFi）→ ESP32 →（UART2）→ STM32 →（4×PWM + 8×方向 + 2×STBY）→ 双 TB6612 → 4×TT 电机
- **供电链路**：电池 7.4V 2S → KCD4 开关 → 分线点 → 两块 TB6612 的 VM + DCP3512（OUT1 = 5.0V → STM32）
- **调试烧录**：USB-TTL（USART1 PA9/PA10）、ST-Link（SWD PA13/PA14）

## 🚀 功能特性

| 特性 | 说明 |
|---|---|
| 🚙 四轮独立驱动 | 板1 管前轮（A 左前、B 右前），板2 管后轮（A 左后、B 右后） |
| 🎮 运动控制 | 前进 / 后退 / 原地左转 / 原地右转 / 停止 / 刹车 |
| ⚡ 调速 | 10%~70% 七档，PWM 上限 70% 保护额定 6V 的 TT 电机 |
| 🧈 软启动 | 起步 300ms 斜坡，降低启动电流冲击，避免电源被拉垮 |
| 🛡️ 状态机 | `DISARMED / IDLE / RUN / ESTOP`，必须 `A` 使能才能动，急停需重新使能 |
| 💬 串口控制 | USART1 单字符指令，115200 8N1，回复文本状态 |
| 📝 启动日志 | 内部 Flash 记录开机次数与复位原因：`BOOT #n RST:... PREV:...` |
| 🧩 模块化框架 | 配置单点、串口封装、电机、底盘、协议、应用调度相互独立 |

## 🔧 硬件组成

| 类别 | 物料 | 说明 |
|---|---|---|
| 主控 | STM32F103C8T6 最小系统板 | HSE 8MHz × 9 = 72MHz |
| 驱动 | TB6612 × 2 | 板1 前轮 / 板2 后轮 |
| 电机 | TT-130 直条减速电机 × 4 | 1:48，额定 6V，无编码器 |
| 电源 | 7.4V 2S 2600mAh 锂电池 | T 插动力公头 |
| 开关 | KCD4 船型开关 | 双刀结构，只用一侧触点串正极 |
| 降压 | DCP3512 | OUT1 = 5.0V → STM32 5V 脚 |
| 调试 | USB-TTL（CH340） | USART1 115200 |
| 烧录 | ST-Link V2 | SWD |
| 底盘 | 4WD 亚克力底盘 | 四驱直条电机 |

## 📌 引脚分配

<details>
<summary>点击展开：完整引脚分配表</summary>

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
| 预留 | PA1 / PA4 | 超声波 Trig / Echo（Echo 分压） |
| 预留 | PB7（TIM4_CH2） | 舵机 SG90 |
| 预留 | PB10 / PB11 | 雷达 USART3 |
| 预留 | PA0 / PA5 / PB3 / PB4 | 四路循迹（PB3/PB4 需关 JTAG） |

</details>

## 🗂️ 代码结构

工程位于 `stm32/car_f103/`（CubeMX + HAL + Keil MDK）：

```text
stm32/car_f103/Core/
├── Inc/
│   ├── bsp_config.h       # 配置单点：引脚、限幅、软启动、功能开关
│   ├── app_main.h         # 应用层入口
│   ├── serial_port.h      # 串口收发封装（USART1/2）
│   ├── motor.h            # 单电机底层驱动
│   ├── chassis.h          # 底盘运动控制 / 状态机 / 软启动
│   ├── comm_protocol.h    # 串口指令协议
│   └── bootlog.h          # Flash 启动日志
└── Src/                   # 对应 .c 实现
```

依赖方向（上层调下层，下层不反向依赖）：

```text
main.c → app_main → comm_protocol → chassis → motor → HAL
                   └→ serial_port
bootlog ← (开机调用一次)
```

## 💬 串口指令

<details>
<summary>点击展开：USART1 指令表（115200 8N1）</summary>

| 指令 | 作用 | 回复 |
|---|---|---|
| `A` / `D` | 使能 / 失能 | `ARM 30%` / `DISARM 30%` |
| `E` | 急停（停止 + 失能 + 锁定） | `ESTOP` |
| `F` / `B` | 前进 / 后退 | `FWD 30%` / `BACK 30%` |
| `L` / `R` | 原地左转 / 右转 | `LEFT 30%` / `RIGHT 30%` |
| `S` / `X` | 停止（滑行）/ 刹车 | `STOP 30%` / `BRAKE 30%` |
| `1`~`7` | 速度 10%~70% | `SPEED 50%` |
| `0` | 速度 0 并停止 | `STOP 00%` |
| `T` | 单电机自检（LF→LR→RF→RR 各 1s，30%） | `TEST LF` … `TEST DONE` |
| `H` | 握手 | `OK` |

> 未使能时发 `F/B/L/R` 会回复 `DISARMED`，需先发 `A`；`T` 自检结束会自动停止并失能。

</details>

## ⚡ 快速开始

```bash
# 1. 用 Keil MDK 打开工程
stm32/car_f103/MDK-ARM/car_f103.uvprojx

# 2. 编译（应 0 Error / 0 Warning）

# 3. ST-Link 接 SWDIO / SWCLK / GND，Download 烧录

# 4. USB-TTL 接 PA9→RXD、PA10→TXD、GND→GND
#    串口助手 115200 文本模式

# 5. 上电应看到：
#    BOOT #n RST: POR PIN PREV: ...
#    STM32 CAR READY
```

**首次试车顺序（车轮架空）：**

```text
H    → OK
T    → TEST LF / LR / RF / RR / TEST DONE
1    → SPEED 10%
A    → ARM 10%
F    → FWD 10%（软启动起步）
S    → STOP
```

## 🔌 接线图

完整接线图（电源图、开关特写、物理电路原理图、信号图、摆放图、检查清单）见：

👉 [文档/电路原理图/小车接线图.html](文档/电路原理图/小车接线图.html)（浏览器打开）

## ⚠️ 已知问题与注意事项

- **带载掉电复位**：落地加载时若电池电压跌落，STM32 可能被拉复位（串口 `BOOT #` 连跳、`RST: POR PIN`）。请保持电池电量充足、供电节点接触良好；必要时在 7.4V 总线并 470~1000µF 电容，软启动已默认开启。
- **串口号变化**：USB-TTL 重新插拔后 COM 号可能改变，以设备管理器为准。
- **方向不对先改代码**：某轮转向反了改 `motor.c` 的 `invert` 表（前轮 -1、后轮 +1 为实测结果），不用拆线。
- **禁止在中断里延时**：`HAL_Delay` 只能在主循环调用（串口中断只把字节放进环形缓冲）。

## 📚 文档

- 📋 [交接文档.md](交接文档.md) —— 进度、待办、踩坑 FAQ、引脚表
- 🧩 [文档/STM32代码框架规划.md](文档/STM32代码框架规划.md) —— 模块划分与接口规划
- 🔌 [文档/电路原理图/小车接线图.html](文档/电路原理图/小车接线图.html) —— 接线图（v1.6）
- 🖼️ [文档/电路原理图/系统架构图.svg](文档/电路原理图/系统架构图.svg) —— 系统架构图

## 📦 版本记录

- **v1.0**（2026-12-29）：首个可运行版本——四电机驱动、串口指令、软启动、状态机、Flash 启动日志、模块化代码框架、接线图与交接文档。

## 🗺️ 后续规划

- [x] 一期：STM32 有线控制四电机（正反转 / 调速 / 差速转向）
- [x] 模块化代码框架（bsp_config / serial_port / motor / chassis / comm_protocol / app_main / bootlog）
- [x] 软启动 + 失联超时保护代码（默认关闭）
- [ ] 解决带载掉电复位（电池 / 供电节点 / 电容）
- [ ] 二期：ESP32 透传（蓝牙 / WiFi），USART2，启用 `CFG_USE_LINK_UART` 与 `CFG_USE_CMD_TIMEOUT`
- [ ] 三期：手机 APK / 小程序遥控
- [ ] 传感器扩展：超声波避障、四路循迹、雷达、舵机云台

<div align="center">

**⭐ 如果这个项目对你有帮助，欢迎 Star 支持一下！**

</div>
