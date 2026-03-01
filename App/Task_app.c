//
// Created by djrs_nagisa on 2026/2/15.
//

#include "Task_app.h"
#include "uart_app.h"
#include "ap3216c.h"
#include "lcd.h"
#include <stdio.h>

typedef struct {
    uint16_t ir;
    uint16_t ps;
    uint16_t als;
} SensorData_t;


#define START_TASK_PRIO 1
#define START_TASK_SIZE 128
TaskHandle_t StartTask_Handler;

#define EBTN_TASK_PRIO 5
#define EBTN_TASK_SIZE 256
TaskHandle_t EBTNTask_Handler;

#define Sensor_Task_PRIO 9
#define Sensor_Task_SIZE 256
TaskHandle_t Sensor_Task_Handler;

#define LCD_TASK_PRIO 4
#define LCD_TASK_SIZE 512
TaskHandle_t LCDTask_Handler;

void start_task(void *pvParameters);

void EBTN_task(void *pvParameters);

void Sensor_task(void *pvParameters);

void LCD_task(void *pvParameters);

void Task_UartTx(void *argument);

QueueHandle_t xTempQueue;

void task_init(void) {
    taskENTER_CRITICAL();
    xTaskCreate((TaskFunction_t) start_task,
                (const char *) "StartTask",
                (uint16_t) START_TASK_SIZE,
                (void *) NULL,
                (UBaseType_t) START_TASK_PRIO,
                (TaskHandle_t *) &StartTask_Handler
    );
    taskEXIT_CRITICAL();
}

void start_task(void *pvParameters) {
    taskENTER_CRITICAL();

    xTempQueue = xQueueCreate(20, sizeof(SensorData_t));

    xTaskCreate(Task_UartRx, "UartRx", 512, NULL, 2, NULL);
    xTaskCreate(Task_UartTx, "UartTx", 512, NULL, 3, NULL);
    xTaskCreate(EBTN_task, "Ebtn_task",EBTN_TASK_SIZE, NULL, EBTN_TASK_PRIO, &EBTNTask_Handler);
    xTaskCreate(Sensor_task, "Sensor_task",Sensor_Task_SIZE, NULL, Sensor_Task_PRIO, &Sensor_Task_Handler);
    xTaskCreate(LCD_task, "LCD_task", LCD_TASK_SIZE, NULL, LCD_TASK_PRIO, &LCDTask_Handler);
    vTaskDelete(StartTask_Handler);
    taskEXIT_CRITICAL();
}

void EBTN_task(void *pvParameters) {
    for (;;) {
        ebtn_APP_Process();
        vTaskDelay(10);
    }
}

void Sensor_task(void *pvParameters) {
    uint8_t ret = ap3216c_init();
    UartDMA_Printf(&g_uart1, "[AP3216C] init %s\r\n", ret ? "FAIL" : "OK");
    for (;;) {
        SensorData_t data;
        ap3216c_read_data(&data.ir, &data.ps, &data.als);
        if (xQueueSend(xTempQueue, &data, 0) != pdPASS) {
            UartDMA_Printf(&g_uart1, "Failed to send sensor data to queue\r\n");
        }

        vTaskDelay(pdMS_TO_TICKS(1000)); // 每1000ms读取一次传感器数据
    }
}

/**
 * @brief  发送任务 - 定时发送心跳
 */
void Task_UartTx(void *argument) {
    SensorData_t data;
    for (;;) {
        if (xQueueReceive(xTempQueue, &data, portMAX_DELAY) == pdPASS) {
            UartDMA_Printf(&g_uart1, "Sensor Data - IR: %u, PS: %u, ALS: %u\r\n", data.ir, data.ps, data.als);
        }
    }
}

/**
 * @brief  LCD测试任务 - 显示基本图形和文字
 */
void LCD_task(void *pvParameters) {
    uint16_t test_step = 0;

    // 在任务中初始化 LCD（因为需要延时）
    UartDMA_Printf(&g_uart1, "\r\n=== Smart Env System Started ===\r\n");
    UartDMA_Printf(&g_uart1, "[System] Initializing LCD...\r\n");

    LCD_Init(); /* LCD 初始化 */

    // 输出系统启动信息
    UartDMA_Printf(&g_uart1, "[LCD] Initialization complete!\r\n");
    UartDMA_Printf(&g_uart1, "[LCD] ID: 0x%04X (%s)\r\n",
                   lcddev.id,
                   lcddev.id == 0x5510
                       ? "NT35510"
                       : lcddev.id == 0x9341
                             ? "ILI9341"
                             : lcddev.id == 0x7789
                                   ? "ST7789"
                                   : lcddev.id == 0x5310
                                         ? "NT35310"
                                         : lcddev.id == 0x7796
                                               ? "ST7796"
                                               : lcddev.id == 0x9806
                                                     ? "ILI9806"
                                                     : lcddev.id == 0x1963
                                                           ? "SSD1963"
                                                           : "Unknown");
    UartDMA_Printf(&g_uart1, "[LCD] Resolution: %dx%d\r\n", lcddev.width, lcddev.height);
    UartDMA_Printf(&g_uart1, "[LCD] Direction: %d\r\n", lcddev.dir);
    UartDMA_Printf(&g_uart1, "=== System Ready ===\r\n\r\n");

    UartDMA_Printf(&g_uart1, "[LCD Task] Started!\r\n");

    // 等待系统稳定
    vTaskDelay(pdMS_TO_TICKS(500));

    // 测试1：清屏为白色
    UartDMA_Printf(&g_uart1, "\r\n[LCD Task] Test 1: Clear screen to WHITE\r\n");
    LCD_Clear(WHITE);
    vTaskDelay(pdMS_TO_TICKS(2000));

    // 测试2：显示标题文字
    UartDMA_Printf(&g_uart1, "[LCD Task] Test 2: Display title text\r\n");
    POINT_COLOR = BLUE;
    LCD_ShowString(10, 10, 300, 24, 24, (u8 *) "Smart Env Monitor");
    POINT_COLOR = BLACK;
    LCD_ShowString(10, 40, 300, 16, 16, (u8 *) "STM32F767 + NT35510");
    LCD_ShowString(10, 60, 300, 16, 16, (u8 *) "FreeRTOS v10.x");
    vTaskDelay(pdMS_TO_TICKS(3000));

    // 测试3：绘制边框
    UartDMA_Printf(&g_uart1, "[LCD Task] Test 3: Draw border\r\n");
    POINT_COLOR = RED;
    LCD_DrawRectangle(5, 5, lcddev.width - 6, lcddev.height - 6);
    POINT_COLOR = BLUE;
    LCD_DrawRectangle(7, 7, lcddev.width - 8, lcddev.height - 8);
    vTaskDelay(pdMS_TO_TICKS(2000));

    // 测试4：绘制图形
    UartDMA_Printf(&g_uart1, "[LCD Task] Test 4: Draw shapes\r\n");
    POINT_COLOR = BLUE;
    LCD_Fill(lcddev.width / 2 - 40, lcddev.height / 2 - 40,
             lcddev.width / 2 + 40, lcddev.height / 2 + 40, BLUE);
    POINT_COLOR = RED;
    LCD_Draw_Circle(lcddev.width / 2, lcddev.height / 2, 60);
    POINT_COLOR = GREEN;
    LCD_Draw_Circle(lcddev.width / 2, lcddev.height / 2, 80);
    vTaskDelay(pdMS_TO_TICKS(3000));

    UartDMA_Printf(&g_uart1, "[LCD Task] Entering color cycle mode...\r\n\r\n");

    // 颜色循环测试
    uint16_t colors[] = {RED, GREEN, BLUE, YELLOW, CYAN, MAGENTA, WHITE, BLACK};
    const char *color_names[] = {"RED", "GREEN", "BLUE", "YELLOW", "CYAN", "MAGENTA", "WHITE", "BLACK"};
    uint8_t num_colors = sizeof(colors) / sizeof(colors[0]);
    uint8_t color_index = 0;

    for (;;) {
        // 清屏为当前颜色
        LCD_Clear(colors[color_index]);

        // 显示颜色名称（使用对比色）
        BACK_COLOR = colors[color_index]; // 文字底色与背景一致
        if (colors[color_index] == WHITE || colors[color_index] == YELLOW) {
            POINT_COLOR = BLACK;
        } else {
            POINT_COLOR = WHITE;
        }

        // 显示测试信息
        char info_buf[64];
        sprintf(info_buf, "Color Test #%d", test_step++);
        LCD_ShowString(lcddev.width / 2 - 80, lcddev.height / 2 - 40, 200, 24, 24, (u8 *) info_buf);

        LCD_ShowString(lcddev.width / 2 - 60, lcddev.height / 2, 200, 24, 24, (u8 *) color_names[color_index]);

        sprintf(info_buf, "0x%04X", colors[color_index]);
        LCD_ShowString(lcddev.width / 2 - 40, lcddev.height / 2 + 30, 200, 16, 16, (u8 *) info_buf);

        UartDMA_Printf(&g_uart1, "[LCD Task] Step %d: %s (0x%04X)\r\n",
                       test_step, color_names[color_index], colors[color_index]);

        color_index = (color_index + 1) % num_colors;
        vTaskDelay(pdMS_TO_TICKS(3000)); // 每3秒切换一次颜色
    }
}

