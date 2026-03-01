//
// Created by djrs_nagisa on 2026/2/15.
//

#ifndef SMART_ENV_UART_APP_H
#define SMART_ENV_UART_APP_H

#include "FreeRTOS.h"
#include "task.h"

/* 任务函数声明 */
void Task_UartRx(void *argument);

void Task_UartTx(void *argument);

#endif //SMART_ENV_UART_APP_H
