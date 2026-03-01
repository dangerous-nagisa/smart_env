//
// Created by djrs_nagisa on 2026/2/15.
//

#ifndef SMART_ENV_MYDEFINE_H
#define SMART_ENV_MYDEFINE_H


/* ============================================
 * 核心驱动层
 * ============================================ */
#include "main.h"
#include "gpio.h"
#include "usart.h"
#include "dma.h"
#include "fmc.h"

/* FreeRTOS */
#include "FreeRTOS.h"
#include "task.h"

/* ============================================
 * BSP 层
 * ============================================ */
#include "../BSP/LED/led.h"
#include "../BSP/delay/delay.h"
#include "../BSP/sys/sys.h"
#include "../BSP/uart/uart_idle_dma.h"
#include "../BSP/AP3216C/ap3216c.h"


/* ============================================
 * 应用层
 * ============================================ */
#include "../App/Task_app.h"
#include "../App/uart_app.h"
#include "../BSP/ebtn/ebtn_APP.h" // 包含头文件


///////////////////////////////////////////////////////////////////////////////////
//定义一些常用的数据类型短关键字
typedef int32_t s32;
typedef int16_t s16;
typedef int8_t s8;

typedef const int32_t sc32;
typedef const int16_t sc16;
typedef const int8_t sc8;

typedef __IO int32_t vs32;
typedef __IO int16_t vs16;
typedef __IO int8_t vs8;

typedef __I int32_t vsc32;
typedef __I int16_t vsc16;
typedef __I int8_t vsc8;

typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;

typedef const uint32_t uc32;
typedef const uint16_t uc16;
typedef const uint8_t uc8;

typedef __IO uint32_t vu32;
typedef __IO uint16_t vu16;
typedef __IO uint8_t vu8;

typedef __I uint32_t vuc32;
typedef __I uint16_t vuc16;
typedef __I uint8_t vuc8;

#define ON	1
#define OFF	0
#define Write_Through() (*(__IO uint32_t*)0XE000EF9C=1UL<<2) //Cache透写模式


#endif //SMART_ENV_MYDEFINE_H
