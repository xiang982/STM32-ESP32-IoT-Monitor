#include "scheduler.h"

volatile uint32_t g_systemTick = 0;

static Task_t tasks[SCH_MAX_TASKS];
static uint8_t taskCount = 0;

void SCH_Init(void)
{
    taskCount = 0;
    for(uint8_t i = 0; i < SCH_MAX_TASKS; i++) {
        tasks[i].taskFunc = NULL;
        tasks[i].period = 0;
        tasks[i].lastTick = 0;
        tasks[i].enabled = 0;
    }
}

void SCH_Update(void)
{
    g_systemTick++;
}

uint8_t SCH_AddTask(TaskFunc taskFunc, uint32_t period)
{
    if(taskCount >= SCH_MAX_TASKS) {
        return 0xFF;
    }
    
    tasks[taskCount].taskFunc = taskFunc;
    tasks[taskCount].period = period;
    tasks[taskCount].lastTick = g_systemTick;
    tasks[taskCount].enabled = 1;
    
    return taskCount++;
}

void SCH_EnableTask(uint8_t taskID)
{
    if(taskID < SCH_MAX_TASKS) {
        tasks[taskID].enabled = 1;
        tasks[taskID].lastTick = g_systemTick;
    }
}

void SCH_DisableTask(uint8_t taskID)
{
    if(taskID < SCH_MAX_TASKS) {
        tasks[taskID].enabled = 0;
    }
}

void SCH_Dispatch(void)
{
    for(uint8_t i = 0; i < taskCount; i++) {
        if(tasks[i].enabled && tasks[i].taskFunc != NULL) {
            if((g_systemTick - tasks[i].lastTick) >= tasks[i].period) {
                tasks[i].lastTick = g_systemTick;
                tasks[i].taskFunc();
            }
        }
    }
}
