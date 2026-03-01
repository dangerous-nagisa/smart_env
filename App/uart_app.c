//
// Created by djrs_nagisa on 2026/2/15.
//

#include "uart_app.h"
#include "uart_idle_dma.h"

/* 全局句柄定义 */
extern UART_HandleTypeDef huart1; /* 使用 usart.c 中的定义 */
UartDMA_t g_uart1;

/* ================================================================
 *                        中断回调
 * ================================================================ */

/**
 * @brief  UART 发送完成回调
 */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART1) {
        UartDMA_TxCplt(&g_uart1);
    }
}

/* ================================================================
 *                        任务实现
 * ================================================================ */

/**
 * @brief  接收任务 - 回显接收到的数据
 */
void Task_UartRx(void *argument) {
    uint8_t rx_buf[128];
    size_t len;

    for (;;) {
        /* 阻塞等待数据 */
        len = UartDMA_Read(&g_uart1, rx_buf, sizeof(rx_buf) - 1, portMAX_DELAY);

        if (len > 0) {
            rx_buf[len] = '\0'; // 添加字符串结束符
            /* 回显 */
            UartDMA_Printf(&g_uart1, "Echo: %s\r\n", rx_buf);

            /* 打印统计 */
            UartDMA_Printf(&g_uart1,
                           "[STAT] Total:%lu Overflow:%lu IDLE:%lu\r\n",
                           g_uart1.rx_total,
                           g_uart1.rx_overflow,
                           g_uart1.idle_count
            );
        }
    }
}
