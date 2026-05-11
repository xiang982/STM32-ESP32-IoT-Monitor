#ifndef __SCHEDULER_H__
#define __SCHEDULER_H__

#include "main.h"
#include <stdint.h>

#define SCH_MAX_TASKS 10

typedef void (*TaskFunc)(void);

typedef struct {
    TaskFunc taskFunc;
    uint32_t period;
    uint32_t lastTick;
    uint8_t enabled;
} Task_t;

void SCH_Init(void);
void SCH_Update(void);
uint8_t SCH_AddTask(TaskFunc taskFunc, uint32_t period);
void SCH_EnableTask(uint8_t taskID);
void SCH_DisableTask(uint8_t taskID);
void SCH_Dispatch(void);

extern volatile uint32_t g_systemTick;

#endif
