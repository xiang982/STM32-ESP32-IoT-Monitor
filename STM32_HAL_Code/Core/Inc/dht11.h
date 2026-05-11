#ifndef __DHT11_H__
#define __DHT11_H__

#include "main.h"
#include <stdint.h>

#define DHT11_PORT GPIOB
#define DHT11_PIN GPIO_PIN_0

#define DHT11_DWT_CLK_FREQ_MHZ 72

typedef struct {
    uint8_t humidity;
    uint8_t temperature;
} DHT11_Data;

typedef enum {
    DHT11_OK = 0,
    DHT11_ERROR = 1,
    DHT11_TIMEOUT = 2,
    DHT11_CHECKSUM_ERROR = 3,
    DHT11_BUSY = 4
} DHT11_Status;

typedef enum {
    DHT11_STATE_IDLE,
    DHT11_STATE_BUSY,
    DHT11_STATE_ERROR
} DHT11_State;



void DHT11_Init(void);
void DHT11_StartRead(void);
void DHT11_Process(void);
void DHT11_Reset(void);
uint8_t DHT11_IsDataReady(void);
DHT11_Status DHT11_GetData(DHT11_Data *data);
DHT11_State DHT11_GetState(void);
DHT11_Status DHT11_GetLastStatus(void);

#endif
