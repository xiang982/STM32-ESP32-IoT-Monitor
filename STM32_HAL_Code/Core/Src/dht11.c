#include "dht11.h"

static DHT11_Data dht11_data;
static uint8_t data_ready = 0;
static uint8_t dht11_busy = 0;

static inline void DHT11_Delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t delay = us * DHT11_DWT_CLK_FREQ_MHZ;
    while((DWT->CYCCNT - start) < delay);
}

static inline uint32_t DHT11_GetTick_us(void)
{
    return DWT->CYCCNT / DHT11_DWT_CLK_FREQ_MHZ;
}

void DHT11_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    
    __HAL_RCC_GPIOB_CLK_ENABLE();
    
    GPIO_InitStruct.Pin = DHT11_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
    
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    
    data_ready = 0;
    dht11_busy = 0;
}

static uint8_t DHT11_ReadByte(void)
{
    uint8_t i, byte = 0;
    uint32_t timeout;
    
    for(i = 0; i < 8; i++) {
        timeout = 10000;
        while(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
            if(--timeout == 0) return 0xFF;
        }
        
        timeout = 10000;
        while(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET) {
            if(--timeout == 0) return 0xFF;
        }
        
        DHT11_Delay_us(40);
        byte <<= 1;
        
        if(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
            byte |= 0x01;
        }
        
        timeout = 10000;
        while(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
            if(--timeout == 0) break;
        }
    }
    return byte;
}

void DHT11_StartRead(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    uint8_t buf[5];
    uint32_t timeout;
    
    if(dht11_busy) return;
    dht11_busy = 1;
    data_ready = 0;
    
    GPIO_InitStruct.Pin = DHT11_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
    
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_RESET);
    DHT11_Delay_us(20000);
    
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    DHT11_Delay_us(30);
    
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
    
    timeout = 10000;
    while(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
        if(--timeout == 0) goto error_exit;
    }
    
    timeout = 10000;
    while(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET) {
        if(--timeout == 0) goto error_exit;
    }
    
    timeout = 10000;
    while(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
        if(--timeout == 0) goto error_exit;
    }
    
    for(uint8_t i = 0; i < 5; i++) {
        buf[i] = DHT11_ReadByte();
        if(buf[i] == 0xFF) goto error_exit;
    }
    
    if((buf[0] + buf[1] + buf[2] + buf[3]) == buf[4]) {
        dht11_data.humidity = buf[0];
        dht11_data.temperature = buf[2];
        data_ready = 1;
    }
    
error_exit:
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    dht11_busy = 0;
}

void DHT11_Process(void)
{
}

void DHT11_Reset(void)
{
    dht11_busy = 0;
    data_ready = 0;
}

uint8_t DHT11_IsDataReady(void)
{
    return data_ready;
}

DHT11_Status DHT11_GetData(DHT11_Data *data)
{
    if(data_ready) {
        data->humidity = dht11_data.humidity;
        data->temperature = dht11_data.temperature;
        data_ready = 0;
        return DHT11_OK;
    }
    return DHT11_BUSY;
}

DHT11_State DHT11_GetState(void)
{
    if(dht11_busy) return DHT11_STATE_BUSY;
    return DHT11_STATE_IDLE;
}

DHT11_Status DHT11_GetLastStatus(void)
{
    return DHT11_OK;
}
