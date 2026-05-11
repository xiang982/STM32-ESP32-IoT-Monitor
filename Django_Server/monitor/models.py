from django.db import models


class SensorData(models.Model):
    adc = models.IntegerField(verbose_name='ADC值')
    temperature = models.FloatField(verbose_name='温度(°C)')
    humidity = models.FloatField(verbose_name='湿度(%)')
    created_at = models.DateTimeField(auto_now_add=True, verbose_name='记录时间')

    class Meta:
        verbose_name = '传感器数据'
        verbose_name_plural = '传感器数据'
        ordering = ['-created_at']

    def __str__(self):
        return f"[{self.created_at}] ADC:{self.adc} Temp:{self.temperature}°C Hum:{self.humidity}%"
