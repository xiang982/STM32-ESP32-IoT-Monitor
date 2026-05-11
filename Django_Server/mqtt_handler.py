#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
MQTT 数据抓取脚本
订阅 EMQX 公共 Broker 上的传感器主题，接收 STM32/ESP32 上传的数据并保存到 MySQL
同时提供 MQTT 发布功能，用于发送控制指令（如唤醒指令）
"""

import os
import sys
import json
import django
import threading
import random

# 设置 Django 环境
# 获取项目根目录（当前文件所在目录）
BASE_DIR = os.path.dirname(os.path.abspath(__file__))
os.environ.setdefault('DJANGO_SETTINGS_MODULE', 'iot_server.settings')
sys.path.insert(0, BASE_DIR)
django.setup()

import paho.mqtt.client as mqtt
from monitor.models import SensorData

# MQTT 配置
# 提示: 请替换为你自己的 MQTT 配置
MQTT_BROKER = "XXX"  # MQTT 服务器地址 (例如: broker.emqx.io)
MQTT_PORT = 1883     # MQTT 服务器端口
MQTT_TOPIC_SENSOR = "XXX/sensor"   # 传感器数据主题
MQTT_TOPIC_CMD = "XXX/cmd"         # 控制指令主题
MQTT_TOPIC_STATUS = "XXX/status"   # 状态信息主题
MQTT_CLIENT_ID_SUB = "XXX_sub"     # 订阅客户端ID
MQTT_CLIENT_ID_PUB = "XXX_pub"     # 发布客户端ID

# 全局 MQTT 客户端（用于发布）
mqtt_pub_client = None
mqtt_sub_client = None


def get_mqtt_pub_client():
    """获取或创建 MQTT 发布客户端"""
    global mqtt_pub_client
    if mqtt_pub_client is None:
        mqtt_pub_client = mqtt.Client(
            client_id=MQTT_CLIENT_ID_PUB,
            callback_api_version=mqtt.CallbackAPIVersion.VERSION2
        )
        mqtt_pub_client.connect(MQTT_BROKER, MQTT_PORT, 60)
        # 启动网络循环（后台线程）
        mqtt_pub_client.loop_start()
        print("[发布] MQTT 发布客户端已启动")
    return mqtt_pub_client


def publish_wakeup_command():
    """发送唤醒指令到 ESP32（同步方式，最可靠）"""
    try:
        # 创建临时客户端
        client = mqtt.Client(
            client_id=f"{MQTT_CLIENT_ID_PUB}_{random.randint(1000,9999)}",
            callback_api_version=mqtt.CallbackAPIVersion.VERSION2
        )
        # 同步连接
        client.connect(MQTT_BROKER, MQTT_PORT, 60)
        client.loop_start()  # 启动网络循环
        
        # 等待连接建立
        import time
        time.sleep(0.5)
        
        # 发布消息
        result = client.publish(MQTT_TOPIC_CMD, "wakeup", qos=1)
        
        if result.rc == mqtt.MQTT_ERR_SUCCESS:
            # 等待消息发送完成
            time.sleep(0.5)
            print("[成功] 唤醒指令已发送")
            success = True
        else:
            print(f"[错误] 唤醒指令发送失败，错误码: {result.rc}")
            success = False
        
        # 清理
        client.loop_stop()
        client.disconnect()
        
        return success
        
    except Exception as e:
        print(f"[错误] 发送唤醒指令时出错: {e}")
        import traceback
        traceback.print_exc()
        return False


def publish_command(command):
    """发送通用指令到 ESP32（同步方式，最可靠）"""
    try:
        # 创建临时客户端
        client = mqtt.Client(
            client_id=f"{MQTT_CLIENT_ID_PUB}_{random.randint(1000,9999)}",
            callback_api_version=mqtt.CallbackAPIVersion.VERSION2
        )
        # 同步连接
        client.connect(MQTT_BROKER, MQTT_PORT, 60)
        client.loop_start()  # 启动网络循环
        
        # 等待连接建立
        import time
        time.sleep(0.5)
        
        # 发布消息
        result = client.publish(MQTT_TOPIC_CMD, command, qos=1)
        
        if result.rc == mqtt.MQTT_ERR_SUCCESS:
            # 等待消息发送完成
            time.sleep(0.5)
            print(f"[成功] 指令 '{command}' 已发送")
            success = True
        else:
            print(f"[错误] 指令发送失败，错误码: {result.rc}")
            success = False
        
        # 清理
        client.loop_stop()
        client.disconnect()
        
        return success
        
    except Exception as e:
        print(f"[错误] 发送指令时出错: {e}")
        import traceback
        traceback.print_exc()
        return False


def on_connect(client, userdata, flags, rc, properties=None):
    """连接回调函数"""
    if rc == 0:
        print(f"[成功] 成功连接到 MQTT Broker: {MQTT_BROKER}")
        print(f"[订阅] 订阅主题: {MQTT_TOPIC_SENSOR}")
        client.subscribe(MQTT_TOPIC_SENSOR)
    else:
        print(f"[错误] 连接失败，返回码: {rc}")


def on_message(client, userdata, msg):
    """消息接收回调函数"""
    try:
        payload = msg.payload.decode('utf-8')
        print(f"\n[接收] 收到消息 [{msg.topic}]: {payload}")

        # 只处理传感器数据主题
        if msg.topic != MQTT_TOPIC_SENSOR:
            return

        # 解析 JSON 数据
        data = json.loads(payload)

        # 提取字段
        adc = data.get('adc')
        temperature = data.get('temperature')
        humidity = data.get('humidity')

        # 验证数据完整性
        if adc is None or temperature is None or humidity is None:
            print("[警告] 数据不完整，跳过保存")
            return

        # 保存到数据库
        sensor_data = SensorData.objects.create(
            adc=adc,
            temperature=temperature,
            humidity=humidity
        )
        print(f"[成功] 数据已保存到数据库: {sensor_data}")

    except json.JSONDecodeError as e:
        print(f"[错误] JSON 解析错误: {e}")
    except Exception as e:
        print(f"[错误] 处理消息时出错: {e}")


def on_disconnect(client, userdata, rc, properties=None):
    """断开连接回调函数"""
    if rc != 0:
        print(f"[警告] 意外断开连接，返回码: {rc}")


def start_mqtt_subscriber():
    """启动 MQTT 订阅客户端（在单独线程中运行）"""
    global mqtt_sub_client
    
    mqtt_sub_client = mqtt.Client(
        client_id=MQTT_CLIENT_ID_SUB,
        callback_api_version=mqtt.CallbackAPIVersion.VERSION2
    )
    
    mqtt_sub_client.on_connect = on_connect
    mqtt_sub_client.on_message = on_message
    mqtt_sub_client.on_disconnect = on_disconnect
    
    try:
        print(f"[连接] 正在连接到 {MQTT_BROKER}:{MQTT_PORT}...")
        mqtt_sub_client.connect(MQTT_BROKER, MQTT_PORT, 60)
        print("[运行] MQTT 订阅服务运行中...\n")
        mqtt_sub_client.loop_forever()
    except KeyboardInterrupt:
        print("\n\n[停止] 收到停止信号，正在关闭...")
        mqtt_sub_client.disconnect()
        print("[退出] 服务已停止")
    except Exception as e:
        print(f"[错误] 发生错误: {e}")


def main():
    """主函数 - 启动订阅服务"""
    print("=" * 50)
    print("[启动] 启动 MQTT 数据抓取服务")
    print("=" * 50)
    start_mqtt_subscriber()


if __name__ == "__main__":
    main()
