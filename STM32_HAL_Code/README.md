# ESP32 + STM32 双机环境监测物联网系统

[![STM32](https://img.shields.io/badge/MCU-STM32F103-blue.svg)](https://www.st.com/en/microcontrollers-microprocessors/stm32f1-series.html)
[![ESP32](https://img.shields.io/badge/Wireless-ESP32-green.svg)](https://www.espressif.com/en/products/socs/esp32)
[![MQTT](https://img.shields.io/badge/Protocol-MQTT-orange.svg)](https://mqtt.org/)
[![License](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

一个基于 **STM32F103** + **ESP32** 双机架构的低功耗环境监测物联网系统。STM32 负责传感器数据采集与本地显示，ESP32 负责网络通信与远程控制，通过 UART 串口协同工作。

## 📋 目录

- [系统概述](#-系统概述)
- [功能特性](#-功能特性)
- [硬件架构](#-硬件架构)
- [软件架构](#-软件架构)
- [双机通信协议](#-双机通信协议)
- [工作模式](#-工作模式)
- [快速开始](#-快速开始)
- [项目结构](#-项目结构)
- [配置说明](#-配置说明)
- [MQTT 指令](#-mqtt-指令)
- [数据格式](#-数据格式)
- [安全保护机制](#-安全保护机制)
- [功耗优化](#-功耗优化)
- [故障排查](#-故障排查)
- [贡献指南](#-贡献指南)
- [许可证](#-许可证)

## 🎯 系统概述

### 设计理念

本系统采用 **双机协作架构**，充分发挥 STM32 和 ESP32 各自的优势：

| 模块 | 职责 | 优势 |
|-----|------|------|
| **STM32F103** | 传感器采集、本地显示、低功耗管理 | 实时性强、外设丰富、低功耗 |
| **ESP32** | WiFi 连接、MQTT 通信、云端交互 | 网络功能强大、处理能力强 |

### 应用场景

- 🏠 智能家居环境监测
- 🌱 农业大棚温湿度监控
- 🏭 工业环境数据采集
- 🔋 电池供电的远程监测站

## ✨ 功能特性

### 核心功能

- 🌡️ **多传感器采集**：ADC 模拟量 + DHT11 温湿度传感器
- 📺 **本地显示**：OLED 128x64 实时显示数据
- 📡 **无线通信**：WiFi + MQTT 远程数据传输
- 🔋 **低功耗管理**：支持睡眠/唤醒机制
- 🛡️ **安全保护**：调试器检测、安全模式、延时保护
- 🔄 **三模式切换**：主动上报 / 按需采集 / 深度睡眠
- ⚡ **实时响应**：UART 中断驱动，毫秒级唤醒

### 硬件特性

- **主控**：STM32F103C8T6 (72MHz ARM Cortex-M3)
- **无线模块**：ESP32-WROOM-32
- **传感器**：DHT11 温湿度 + ADC 光敏/电压检测
- **显示**：SSD1306 128x64 OLED (I2C)
- **调试**：LED 指示灯 + 串口输出

## 🔧 硬件架构

### 系统架构图

```
┌─────────────────────────────────────────────────────────────────────┐
│                        双机系统架构                                  │
├─────────────────────────────────────────────────────────────────────┤
│                                                                     │
│  ┌─────────────────────────┐         UART (115200)         ┌─────────────────────────┐
│  │      STM32F103          │ ◄────────────────────────────►│        ESP32            │
│  │    (数据采集端)          │      PB10/PB11 ↔ GPIO26/27   │     (网络通信端)         │
│  │                         │                               │                         │
│  │  ┌─────────────────┐    │                               │  ┌─────────────────┐    │
│  │  │   DHT11 传感器   │    │                               │  │   WiFi 模块      │    │
│  │  │  (PB0) 温湿度   │    │                               │  │  (内置) 2.4GHz  │    │
│  │  └─────────────────┘    │                               │  └─────────────────┘    │
│  │                         │                               │                         │
│  │  ┌─────────────────┐    │                               │  ┌─────────────────┐    │
│  │  │   ADC 通道 1     │    │                               │  │   MQTT 客户端    │    │
│  │  │  (PA1) 光敏/电压 │    │                               │  │  broker.emqx.io │    │
│  │  └─────────────────┘    │                               │  └─────────────────┘    │
│  │                         │                               │                         │
│  │  ┌─────────────────┐    │                               │         │               │
│  │  │  OLED 128x64    │    │                               │         │ WiFi          │
│  │  │ (I2C1) 本地显示  │    │                               │         ▼               │
│  │  └─────────────────┘    │                               │  ┌─────────────────┐    │
│  │                         │                               │  │   云端服务器      │    │
│  │  ┌─────────────────┐    │                               │  │  MQTT Broker    │    │
│  │  │  LED 指示灯      │    │                               │  └─────────────────┘    │
│  │  │ (PC13) 状态指示  │    │                               │                         │
│  │  └─────────────────┘    │                               │                         │
│  │                         │                               │                         │
│  │  ┌─────────────────┐    │                               │                         │
│  │  │  安全模式按键    │    │                               │                         │
│  │  │ (PA0) 调试保护   │    │                               │                         │
│  │  └─────────────────┘    │                               │                         │
│  └─────────────────────────┘                               └─────────────────────────┘
│                                                                     │
└─────────────────────────────────────────────────────────────────────┘
```

### 硬件连接表

#### STM32 引脚分配

| 引脚 | 功能 | 连接设备 | 说明 |
|-----|------|---------|------|
| PA0 | GPIO_Input | 按键 | 安全模式检测 |
| PA1 | ADC1_IN1 | 光敏电阻/电位器 | 模拟量采集 |
| PB0 | GPIO_Output | DHT11 数据脚 | 温湿度传感器 |
| PB6 | I2C1_SCL | OLED SCL | I2C 时钟 |
| PB7 | I2C1_SDA | OLED SDA | I2C 数据 |
| PB10 | USART3_TX | ESP32 GPIO26 | UART 发送 |
| PB11 | USART3_RX | ESP32 GPIO27 | UART 接收 |
| PB12 | GPIO_Output | LED2 | 光控指示灯 |
| PC13 | GPIO_Output | LED1 | 系统指示灯 |

#### ESP32 引脚分配

| 引脚 | 功能 | 连接设备 | 说明 |
|-----|------|---------|------|
| GPIO26 | UART2_RX | STM32 PB10 | UART 接收 |
| GPIO27 | UART2_TX | STM32 PB11 | UART 发送 |

### 硬件连接示意图

```
STM32F103                    ESP32
┌─────────┐                 ┌─────────┐
│  PB10   │ ───────────────►│ GPIO26  │
│  (TX)   │                 │  (RX)   │
│         │                 │         │
│  PB11   │ ◄───────────────│ GPIO27  │
│  (RX)   │                 │  (TX)   │
│         │                 │         │
│  GND    │ ────────────────│  GND    │
│  3.3V   │ ────────────────│  3.3V   │
└─────────┘                 └─────────┘
```

## 💻 软件架构

### 软件分层架构

```
┌─────────────────────────────────────────────────────────────────────┐
│                         应用层 (Application)                         │
├─────────────────────────────────────────────────────────────────────┤
│  STM32 侧                    │              ESP32 侧                 │
│  ┌────────────────────────┐ │  ┌─────────────────────────────────┐  │
│  │ 任务调度器 (Scheduler)  │ │  │      模式管理器 (Mode Manager)   │  │
│  │  - ADC 采集任务         │ │  │  - 待机模式 (MODE_STANDBY)       │  │
│  │  - DHT11 读取任务       │ │  │  - 模式A: 间歇性上报             │  │
│  │  - OLED 显示任务        │ │  │  - 模式B: 按需采集               │  │
│  │  - LED 控制任务         │ │  │  - 模式C: 深度睡眠               │  │
│  │  - 数据发送任务         │ │  │                                   │  │
│  └────────────────────────┘ │  ├─────────────────────────────────┤  │
│  ┌────────────────────────┐ │  │      指令处理器 (Command Handler)│  │
│  │ 命令处理器 (Command)    │ │  │  - MQTT 指令解析                 │  │
│  │  - CMD_WAKEUP (0x01)   │ │  │  - UART 命令发送                 │  │
│  │  - CMD_SLEEP (0x02)    │ │  │  - 状态管理                      │  │
│  │  - CMD_GET_DATA (0x03) │ │  │                                   │  │
│  └────────────────────────┘ │  └─────────────────────────────────┘  │
├─────────────────────────────────────────────────────────────────────┤
│                         通信层 (Communication)                       │
├─────────────────────────────────────────────────────────────────────┤
│  STM32 侧                    │              ESP32 侧                 │
│  ┌────────────────────────┐ │  ┌─────────────────────────────────┐  │
│  │    UART3 驱动 (HAL)     │◄─┼─►│       UART2 驱动                │  │
│  │  - 中断接收             │ │  │  - 命令发送/接收                 │  │
│  │  - 命令解析             │ │  │                                   │  │
│  └────────────────────────┘ │  ├─────────────────────────────────┤  │
│                             │  │       WiFi 管理器 (WiFi Manager) │  │
│                             │  │  - 连接管理                      │  │
│                             │  │  - 断线重连                      │  │
│                             │  ├─────────────────────────────────┤  │
│                             │  │      MQTT 客户端 (PubSubClient)  │  │
│                             │  │  - 发布传感器数据                │  │
│                             │  │  - 订阅控制指令                  │  │
│                             │  │  - 状态上报                      │  │
│                             │  └─────────────────────────────────┘  │
├─────────────────────────────────────────────────────────────────────┤
│                         硬件抽象层 (HAL/BSP)                         │
├─────────────────────────────────────────────────────────────────────┤
│  STM32 侧                    │              ESP32 侧                 │
│  ┌────────────────────────┐ │  ┌─────────────────────────────────┐  │
│  │   STM32 HAL 库          │ │  │       Arduino Core              │  │
│  │  - GPIO/ADC/TIM/I2C    │ │  │  - GPIO/WiFi/Timer              │  │
│  │  - UART/PWR            │ │  │  - Deep Sleep                   │  │
│  └────────────────────────┘ │  └─────────────────────────────────┘  │
│  ┌────────────────────────┐ │                                       │
│  │    外设驱动             │ │                                       │
│  │  - DHT11 驱动           │ │                                       │
│  │  - OLED 驱动 (SSD1306)  │ │                                       │
│  │  - 调度器               │ │                                       │
│  └────────────────────────┘ │                                       │
└─────────────────────────────────────────────────────────────────────┘
```

### 任务调度系统 (STM32)

STM32 使用基于定时器的协作式任务调度器：

| 任务 | 周期 | 功能 |
|-----|------|------|
| Task_ADC_Read | 100ms | ADC 多采样平均 |
| Task_DHT11_Read | 2000ms | 触发温湿度读取 |
| Task_OLED_Update | 200ms | 刷新显示内容 |
| Task_LED_Control | 100ms | 光控指示灯 |
| Task_ESP32_Send | 5000ms | 发送 JSON 数据 |

## 📡 双机通信协议

### UART 通信参数

- **波特率**：115200 bps
- **数据位**：8 bit
- **停止位**：1 bit
- **校验位**：None
- **流控**：None

### 命令协议

#### 命令定义

| 命令码 | 名称 | 方向 | 说明 |
|-------|------|------|------|
| 0x01 | CMD_WAKEUP | ESP32 → STM32 | 唤醒 STM32 |
| 0x02 | CMD_SLEEP | ESP32 → STM32 | 命令 STM32 进入睡眠 |
| 0x03 | CMD_GET_DATA | ESP32 → STM32 | 请求立即采集数据 |

#### 响应格式

| 响应 | 说明 |
|------|------|
| `WAKEUP_OK\r\n` | 唤醒成功确认 |
| `SLEEP_OK\r\n` | 睡眠成功确认 |
| `UNKNOWN_CMD\r\n` | 未知命令错误 |

#### 数据格式

传感器数据以 JSON 格式通过 UART 发送：

```json
{"adc":2048,"temperature":25,"humidity":68}
```

### 通信流程

#### 唤醒流程

```
ESP32                    STM32
  │                        │
  │───── CMD_WAKEUP ──────►│
  │                        │ (中断唤醒)
  │◄──── WAKEUP_OK ────────│
  │                        │
  │                        │ [退出睡眠模式]
  │                        │ [重启任务调度]
  │                        │
```

#### 数据采集流程

```
ESP32                    STM32
  │                        │
  │───── CMD_GET_DATA ────►│
  │                        │ [立即采集ADC]
  │                        │ [读取DHT11]
  │◄──── JSON Data ────────│
  │                        │
```

#### 睡眠流程

```
ESP32                    STM32
  │                        │
  │───── CMD_SLEEP ───────►│
  │                        │ [5秒安全延时]
  │◄──── SLEEP_OK ─────────│
  │                        │ [停止任务调度]
  │                        │ [进入STOP模式]
  │                        │
```

## 🎯 工作模式

### 系统整体工作模式

整个双机系统支持三种工作模式，由 ESP32 通过 MQTT 指令控制：

#### 模式 A：间歇性主动上报 (MODE_PERIODIC)

**工作流程**：
1. ESP32 收到 `mode_a` 指令
2. ESP32 发送 `CMD_WAKEUP` 唤醒 STM32
3. STM32 进入激活模式，开始周期性采集
4. STM32 每 5 秒通过 UART 发送 JSON 数据
5. ESP32 接收并转发到 MQTT
6. 35 秒后，ESP32 发送 `CMD_SLEEP` 命令 STM32 睡眠
7. STM32 进入 STOP 模式
8. ESP32 进入深度睡眠（5分钟）
9. 定时器唤醒，循环执行步骤 2

**适用场景**：周期性环境监测、定时数据上报

#### 模式 B：被动按需采集 (MODE_ON_DEMAND)

**工作流程**：
1. ESP32 收到 `mode_b` 或 `get` 指令
2. ESP32 确保 STM32 唤醒（如未唤醒则发送 `CMD_WAKEUP`）
3. ESP32 发送 `CMD_GET_DATA` 命令
4. STM32 立即采集数据并返回 JSON
5. ESP32 转发到 MQTT
6. 返回待机状态

**适用场景**：实时查询、按需获取当前环境数据

#### 模式 C：安全待机/深度睡眠 (MODE_SLEEP)

**工作流程**：
1. ESP32 收到 `mode_c` 或 `sleep` 指令
2. ESP32 发送 `CMD_SLEEP` 命令 STM32 进入睡眠
3. ESP32 发布状态到 MQTT
4. ESP32 立即进入深度睡眠

**适用场景**：长时间无人值守、电池供电节能

### STM32 本地模式

STM32 独立运行时有三种模式：

| 模式 | 状态值 | 说明 |
|-----|-------|------|
| MODE_SLEEP | 0 | 睡眠模式 - CPU 停止，UART 可唤醒 |
| MODE_ACTIVE | 1 | 激活模式 - 正常采集和发送数据 |
| MODE_SAFE_DEBUG | 2 | 安全调试模式 - 禁用睡眠，方便调试 |

## 🚀 快速开始

### 开发环境

#### STM32 开发环境

- **IDE**: STM32CubeIDE 或 Keil MDK
- **固件库**: STM32CubeF1 HAL 库
- **调试器**: ST-Link V2

#### ESP32 开发环境

- **IDE**: Arduino IDE 或 PlatformIO
- **开发板支持**: ESP32 Arduino Core

### 硬件准备

| 组件 | 型号 | 数量 |
|-----|------|------|
| 主控板 | STM32F103C8T6 最小系统板 | 1 |
| 无线模块 | ESP32-WROOM-32 开发板 | 1 |
| 温湿度传感器 | DHT11 | 1 |
| 显示屏 | SSD1306 128x64 OLED (I2C) | 1 |
| 光敏传感器 | 光敏电阻模块 | 1 |
| LED | 3mm LED (红/绿) | 2 |
| 电阻 | 10KΩ | 若干 |
| 按键 | 轻触开关 | 1 |

### 接线步骤

1. **连接 STM32 与 ESP32**
   ```
   STM32 PB10 (TX) → ESP32 GPIO26 (RX)
   STM32 PB11 (RX) → ESP32 GPIO27 (TX)
   STM32 GND       → ESP32 GND
   STM32 3.3V      → ESP32 3.3V (可选，可独立供电)
   ```

2. **连接传感器到 STM32**
   ```
   DHT11 VCC  → 3.3V
   DHT11 GND  → GND
   DHT11 DATA → PB0
   
   OLED VCC   → 3.3V
   OLED GND   → GND
   OLED SCL   → PB6
   OLED SDA   → PB7
   
   光敏模块   → PA1 (ADC1_IN1)
   ```

### 软件烧录

#### 1. 烧录 STM32 固件

1. 打开 STM32CubeIDE，导入项目
2. 编译项目
3. 连接 ST-Link 调试器
4. 点击下载按钮烧录

#### 2. 烧录 ESP32 固件

1. 打开 Arduino IDE
2. 安装 ESP32 开发板支持包
3. 打开 `sketch_mar19a.ino`
4. 修改 WiFi 和 MQTT 配置：
   ```cpp
   const char* ssid = "YOUR_WIFI_SSID";
   const char* password = "YOUR_WIFI_PASSWORD";
   const char* mqtt_server = "broker.emqx.io";
   ```
5. 选择开发板 `ESP32 Dev Module`
6. 编译并上传

### 验证运行

1. **上电自检**
   - STM32 OLED 显示 "System Active"
   - ESP32 串口输出连接信息

2. **功能测试**
   ```bash
   # 测试单次采集
   mosquitto_pub -h broker.emqx.io -t "xy_unique_id_123/cmd" -m "get"
   
   # 监听数据
   mosquitto_sub -h broker.emqx.io -t "xy_unique_id_123/sensor"
   ```

## 📁 项目结构

```
project1/
├── Core/                           # STM32 核心代码
│   ├── Inc/                       # 头文件
│   │   ├── main.h                 # 主程序头文件
│   │   ├── dht11.h                # DHT11 驱动
│   │   ├── oled.h                 # OLED 驱动
│   │   └── scheduler.h            # 任务调度器
│   └── Src/                       # 源文件
│       ├── main.c                 # 主程序
│       ├── dht11.c                # DHT11 驱动实现
│       ├── oled.c                 # OLED 驱动实现
│       └── scheduler.c            # 任务调度器实现
├── Drivers/                        # HAL 库和 CMSIS
│   ├── CMSIS/                     # ARM CMSIS 核心
│   └── STM32F1xx_HAL_Driver/      # STM32 HAL 驱动
├── .vscode/                        # VS Code 配置
├── README.md                       # 项目说明文档
└── sketch_mar19a/                  # ESP32 代码 (Arduino)
    └── sketch_mar19a.ino          # ESP32 主程序
```

## ⚙️ 配置说明

### STM32 配置 (main.h)

```c
// 系统运行模式定义
typedef enum {
    MODE_SLEEP = 0,      // 睡眠模式
    MODE_ACTIVE = 1,     // 激活模式
    MODE_SAFE_DEBUG = 2  // 安全调试模式
} SystemMode_t;

// 唤醒命令定义
#define CMD_WAKEUP      0x01
#define CMD_SLEEP       0x02
#define CMD_GET_DATA    0x03

// 安全保护配置
#define SAFE_MODE_DELAY_MS      5000    // 进入睡眠前的安全延时
#define BOOT_CHECK_TIME_MS      3000    // 启动检测时间
```

### ESP32 配置

```cpp
// WiFi 配置
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// MQTT 配置
const char* mqtt_server = "broker.emqx.io";
const char* mqtt_topic_publish = "xy_unique_id_123/sensor";
const char* mqtt_topic_subscribe = "xy_unique_id_123/cmd";
const char* mqtt_topic_status = "xy_unique_id_123/status";

// 定时参数
const unsigned long PERIODIC_INTERVAL = 5 * 60 * 1000000ULL;  // 5分钟
const unsigned long DATA_COLLECTION_TIME = 35000;             // 35秒
```

## 📡 MQTT 指令

### 指令列表

向 `{unique_id}/cmd` 主题发送指令：

| 指令 | 别名 | 功能 |
|-----|------|------|
| `mode_a` | `periodic` | 启动间歇性主动上报模式 |
| `mode_b` | `capture`, `get` | 执行单次数据采集 |
| `mode_c` | `sleep` | 进入深度睡眠模式 |
| `wakeup` | - | 手动唤醒 STM32 |
| `status` | - | 查询系统状态 |

### 使用示例

```bash
# 启动模式A (周期性上报)
mosquitto_pub -h broker.emqx.io -t "xy_unique_id_123/cmd" -m "mode_a"

# 单次采集
mosquitto_pub -h broker.emqx.io -t "xy_unique_id_123/cmd" -m "get"

# 进入睡眠
mosquitto_pub -h broker.emqx.io -t "xy_unique_id_123/cmd" -m "sleep"

# 查询状态
mosquitto_pub -h broker.emqx.io -t "xy_unique_id_123/cmd" -m "status"

# 监听传感器数据
mosquitto_sub -h broker.emqx.io -t "xy_unique_id_123/sensor"

# 监听系统状态
mosquitto_sub -h broker.emqx.io -t "xy_unique_id_123/status"
```

## 📊 数据格式

### 传感器数据 (MQTT 发布)

主题: `{unique_id}/sensor`

```json
{
  "adc": 2048,
  "temperature": 25,
  "humidity": 68
}
```

| 字段 | 类型 | 说明 |
|-----|------|------|
| adc | int | ADC 采集值 (0-4095) |
| temperature | int | 温度值 (℃) |
| humidity | int | 湿度值 (%) |

### 系统状态 (MQTT 发布)

主题: `{unique_id}/status`

```json
{
  "status": "mode_change",
  "info": "MODE_A_PERIODIC_STARTED",
  "timestamp": 1234567890
}
```

状态类型：
- `mode_change` - 模式切换通知
- `error` - 错误信息
- `control` - 控制响应
- `system` - 系统事件

## 🛡️ 安全保护机制

### 1. 调试器检测

STM32 启动时检测调试器连接：
```c
if(CheckDebuggerAttached()) {
    g_safeModeEnabled = 1;
    g_systemMode = MODE_SAFE_DEBUG;
    // 禁用睡眠，防止调试时失联
}
```

### 2. 安全模式按键

按住 PA0 按键上电进入安全模式：
- OLED 显示 "SAFE MODE!"
- 禁用自动睡眠功能
- 方便调试和开发

### 3. 睡眠延时保护

进入睡眠前有 5 秒倒计时：
- OLED 显示倒计时
- 期间可通过 UART 命令取消
- 防止意外进入睡眠

### 4. 看门狗保护

STM32 内置独立看门狗 (IWDG)：
- 防止程序跑飞
- 自动复位恢复

## ⚡ 功耗优化

### 功耗数据

| 状态 | STM32 | ESP32 | 总功耗 | 说明 |
|-----|-------|-------|-------|------|
| 全速运行 | ~15mA | ~80mA | ~95mA | 正常采集模式 |
| STM32 睡眠 | ~5μA | ~80mA | ~80mA | STM32 在 STOP 模式 |
| 深度睡眠 | ~5μA | ~10μA | ~15μA | 双机都睡眠 |

### 优化策略

1. **STM32 低功耗模式**
   - 使用 STOP 模式而非 STANDBY
   - 保留 UART 唤醒功能
   - 关闭不必要的外设时钟

2. **ESP32 深度睡眠**
   - 使用 `esp_deep_sleep_start()`
   - 配置定时器唤醒
   - 保持 WiFi 连接参数

3. **采集周期优化**
   - 根据需求调整 `PERIODIC_INTERVAL`
   - 平衡数据实时性和功耗

## 🔍 故障排查

### 常见问题

#### 1. STM32 无法唤醒

**现象**：发送 `wakeup` 指令无响应

**排查**：
- 检查 UART 连接线 (PB10/PB11)
- 确认波特率一致 (115200)
- 检查 STM32 是否处于安全模式
- 使用串口助手直接发送 0x01 测试

#### 2. DHT11 读取失败

**现象**：温度和湿度显示 "--"

**排查**：
- 检查 PB0 连接
- 确认 DHT11 供电正常 (3.3V)
- 检查数据线是否接上拉电阻
- 读取间隔不小于 2 秒

#### 3. OLED 无显示

**现象**：OLED 黑屏

**排查**：
- 检查 I2C 地址 (默认 0x78)
- 确认 PB6/PB7 连接
- 检查 OLED 供电
- 使用 I2C 扫描程序检测设备

#### 4. MQTT 连接失败

**现象**：ESP32 串口显示连接失败

**排查**：
- 检查 WiFi 名称和密码
- 确认网络连接正常
- 检查 MQTT Broker 地址
- 查看防火墙设置

#### 5. 数据无法发送到云端

**现象**：MQTT 订阅收不到数据

**排查**：
- 检查 MQTT 主题名称
- 确认 `unique_id` 设置正确
- 使用 MQTT 客户端工具测试
- 检查 JSON 格式是否正确

### 调试技巧

1. **串口调试**
   - STM32：使用 USB 转串口连接 PA9/PA10
   - ESP32：使用内置 USB 串口

2. **LED 指示**
   - PC13 LED 闪烁：系统运行正常
   - PB12 LED：光控指示 (ADC < 2000 时亮)

3. **OLED 显示**
   - 实时显示 ADC 和温湿度
   - 显示当前运行模式

## 🤝 贡献指南

欢迎提交 Issue 和 Pull Request！

1. Fork 本仓库
2. 创建特性分支 (`git checkout -b feature/AmazingFeature`)
3. 提交更改 (`git commit -m 'Add some AmazingFeature'`)
4. 推送到分支 (`git push origin feature/AmazingFeature`)
5. 打开 Pull Request

## 📄 许可证

本项目采用 [MIT](LICENSE) 许可证开源。

```
MIT License

Copyright (c) 2024 [Your Name]

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
```

## 🙏 致谢

- [STMicroelectronics](https://www.st.com/) - STM32 芯片和 HAL 库
- [Espressif](https://www.espressif.com/) - ESP32 芯片和 Arduino 支持
- [EMQX](https://www.emqx.io/) - 免费 MQTT Broker 服务
- [Arduino](https://www.arduino.cc/) - 开源硬件平台

---

⭐ 如果这个项目对你有帮助，请给它一个 Star！

📧 如有问题，欢迎通过 Issue 或邮件联系。
