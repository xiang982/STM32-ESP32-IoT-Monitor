from django.urls import path
from . import views

app_name = 'monitor'

urlpatterns = [
    path('', views.sensor_data_list, name='data_list'),
    path('api/data/', views.sensor_data_api, name='data_api'),
    path('api/wakeup/', views.wakeup_device, name='wakeup'),
    path('api/command/', views.send_command, name='send_command'),
]
