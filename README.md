# 嵌入式环境监测系统

一个基于 STM32 + ESP32 + Django 的物联网环境监测系统，支持温度、湿度、光照等传感器数据采集和远程监控。

## 📁 项目结构

```
嵌入式环境检测/
├── Django_Server/          # Django 后端服务器
│   ├── iot_server/         # Django 项目配置
│   │   └── settings.py     # 配置文件 (需要修改数据库和密钥)
│   ├── monitor/            # 监控应用
│   ├── mqtt_handler.py     # MQTT 数据处理脚本 (需要修改MQTT配置)
│   └── manage.py           # Django 管理脚本
├── ESP32_MQTT_Gateway/     # ESP32 MQTT 网关
│   └── ESP32_MQTT_Gateway.ino  # Arduino 代码 (需要修改WiFi和MQTT配置)
├── STM32_HAL_Code/         # STM32 HAL 库代码
│   ├── Core/               # 核心代码
│   ├── Drivers/            # HAL 驱动
│   └── MDK-ARM/            # Keil 工程文件
└── 硬件接线与电路说明.md    # 硬件接线说明
```

## ⚙️ 配置说明

### 1. Django 服务器配置

**文件位置**: `Django_Server/iot_server/settings.py`

需要修改的配置项：

```python
# 1. Django SECRET_KEY (必须修改，用于安全加密)
# 生成新的密钥命令: python -c "import secrets; print(secrets.token_urlsafe(50))"
SECRET_KEY = 'XXX'

# 2. 数据库配置 (根据你的MySQL设置修改)
DATABASES = {
    'default': {
        'ENGINE': 'django.db.backends.mysql',
        'NAME': 'XXX',      # 数据库名称
        'USER': 'XXX',      # 数据库用户名
        'PASSWORD': 'XXX',  # 数据库密码
        'HOST': 'XXX',      # 数据库主机地址 (如: localhost)
        'PORT': 'XXX',      # 数据库端口 (如: 3306)
    }
}
```

**文件位置**: `Django_Server/mqtt_handler.py`

```python
# MQTT 配置
MQTT_BROKER = "XXX"  # MQTT服务器地址 (如: broker.emqx.io)
MQTT_PORT = 1883     # MQTT端口
MQTT_TOPIC_SENSOR = "XXX/sensor"   # 传感器数据主题
MQTT_TOPIC_CMD = "XXX/cmd"         # 控制指令主题
MQTT_TOPIC_STATUS = "XXX/status"   # 状态主题
MQTT_CLIENT_ID_SUB = "XXX_sub"     # 订阅客户端ID
MQTT_CLIENT_ID_PUB = "XXX_pub"     # 发布客户端ID
```

### 2. ESP32 配置

**文件位置**: `ESP32_MQTT_Gateway/ESP32_MQTT_Gateway.ino`

需要修改的配置项：

```cpp
// WiFi 配置
const char* ssid = "XXX";         // 你的WiFi名称
const char* password = "XXX";     // 你的WiFi密码
const char* mqtt_server = "XXX";  // MQTT服务器地址

// MQTT 主题配置 (建议使用唯一标识符，避免与其他用户冲突)
const char* mqtt_topic_publish = "XXX/sensor";   // 发布传感器数据
const char* mqtt_topic_subscribe = "XXX/cmd";    // 订阅控制指令
const char* mqtt_topic_status = "XXX/status";    // 发布状态信息
```

> **注意**: ESP32 和 Django 的 MQTT 主题必须保持一致！

### 3. STM32 配置

STM32 代码通过串口与 ESP32 通信，无需直接配置网络参数。

## 🚀 快速开始

### 环境要求

- Python 3.8+
- MySQL 5.7+
- Arduino IDE (用于 ESP32)
- Keil MDK (用于 STM32)

### 1. 后端部署

```bash
# 进入 Django 目录
cd Django_Server

# 创建虚拟环境
python -m venv venv

# 激活虚拟环境
# Windows:
venv\Scripts\activate
# Linux/Mac:
source venv/bin/activate

# 安装依赖
pip install django mysqlclient paho-mqtt

# 创建数据库 (在MySQL中)
CREATE DATABASE iot_system CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;

# 执行数据库迁移
python manage.py migrate

# 创建超级用户 (可选)
python manage.py createsuperuser

# 启动开发服务器
python manage.py runserver
```

### 2. 启动 MQTT 数据处理器

```bash
# 在另一个终端中运行
python mqtt_handler.py
```

### 3. 硬件部署

1. **STM32**: 使用 Keil 编译并烧录代码
2. **ESP32**: 使用 Arduino IDE 编译并烧录代码
3. **接线**: 参考 `硬件接线与电路说明.md`

## 📡 MQTT 主题说明

| 主题 | 方向 | 说明 |
|------|------|------|
| `XXX/sensor` | STM32/ESP32 → 服务器 | 传感器数据上报 |
| `XXX/cmd` | 服务器 → ESP32 | 控制指令 (wakeup/get/mode_a/sleep/status) |
| `XXX/status` | ESP32 → 服务器 | 设备状态上报 |

## 🔧 常用指令

使用 MQTTX 客户端测试 MQTT:

```bash
# 订阅传感器数据
mosquitto_sub -h broker.emqx.io -t "XXX/sensor"

# 发送唤醒指令
mosquitto_pub -h broker.emqx.io -t "XXX/cmd" -m "wakeup"

# 获取单次数据
mosquitto_pub -h broker.emqx.io -t "XXX/cmd" -m "get"

# 切换到模式A (定时上报)
mosquitto_pub -h broker.emqx.io -t "XXX/cmd" -m "mode_a"

# 进入睡眠模式
mosquitto_pub -h broker.emqx.io -t "XXX/cmd" -m "sleep"

# 查询状态
mosquitto_pub -h broker.emqx.io -t "XXX/cmd" -m "status"
```

## 📝 注意事项

1. **安全性**: 
   - 生产环境请使用强密码
   - 建议使用私有 MQTT Broker 而非公共 Broker
   - Django DEBUG 模式在生产环境中应设置为 False

2. **主题唯一性**: 
   - MQTT 主题建议使用唯一标识符 (如你的姓名缩写+随机数)
   - 避免使用示例中的主题，防止数据冲突

3. **数据库**: 
   - 确保 MySQL 服务已启动
   - 数据库字符集建议使用 utf8mb4

## 🔗 相关资源

- [Django 文档](https://docs.djangoproject.com/)
- [EMQX 公共 MQTT Broker](https://www.emqx.com/en/mqtt/public-mqtt5-broker)
- [Arduino ESP32](https://docs.espressif.com/projects/arduino-esp32/)

## 📄 许可证

MIT License
