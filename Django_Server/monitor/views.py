from django.shortcuts import render
from django.http import JsonResponse
from django.views.decorators.csrf import csrf_exempt
import json
import sys
import os

# 导入 MQTT 发布功能
# 将项目根目录添加到 Python 路径
BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if BASE_DIR not in sys.path:
    sys.path.insert(0, BASE_DIR)

from mqtt_handler import publish_wakeup_command, publish_command
from .models import SensorData


def sensor_data_list(request):
    """
    传感器数据列表视图
    获取最近 5 条传感器记录并传递给模板
    """
    recent_data = SensorData.objects.all()[:5]

    context = {
        'sensor_data_list': recent_data,
        'title': '环境监测数据',
    }
    return render(request, 'monitor/data_list.html', context)


def sensor_data_api(request):
    """
    API 接口：返回最近 5 条传感器数据的 JSON 格式
    """
    recent_data = SensorData.objects.all()[:5]

    data_list = []
    for item in recent_data:
        data_list.append({
            'id': item.id,
            'adc': item.adc,
            'temperature': float(item.temperature),
            'humidity': float(item.humidity),
            'created_at': item.created_at.strftime('%Y-%m-%d %H:%M:%S')
        })

    return JsonResponse({
        'success': True,
        'data': data_list
    })


@csrf_exempt
def wakeup_device(request):
    """
    唤醒设备视图
    发送唤醒指令到 ESP32，然后 ESP32 会唤醒 STM32 开始采集数据
    """
    if request.method != 'POST':
        return JsonResponse({
            'success': False,
            'message': '只支持 POST 请求'
        })

    try:
        # 发送唤醒指令
        success = publish_wakeup_command()

        if success:
            return JsonResponse({
                'success': True,
                'message': '唤醒指令已发送，设备正在启动...'
            })
        else:
            return JsonResponse({
                'success': False,
                'message': '唤醒指令发送失败，请检查 MQTT 连接'
            })

    except Exception as e:
        return JsonResponse({
            'success': False,
            'message': f'发送唤醒指令时出错: {str(e)}'
        })


@csrf_exempt
def send_command(request):
    """
    发送通用指令到 ESP32
    支持的指令: wakeup, mode_a, mode_b, mode_c, status 等
    """
    if request.method != 'POST':
        return JsonResponse({
            'success': False,
            'message': '只支持 POST 请求'
        })

    try:
        # 解析请求数据
        if request.content_type == 'application/json':
            data = json.loads(request.body)
            command = data.get('command', 'wakeup')
        else:
            command = request.POST.get('command', 'wakeup')

        # 发送指令
        success = publish_command(command)

        if success:
            return JsonResponse({
                'success': True,
                'message': f'指令 "{command}" 已发送'
            })
        else:
            return JsonResponse({
                'success': False,
                'message': '指令发送失败，请检查 MQTT 连接'
            })

    except Exception as e:
        return JsonResponse({
            'success': False,
            'message': f'发送指令时出错: {str(e)}'
        })
