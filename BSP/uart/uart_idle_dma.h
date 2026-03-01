//
// Created by djrs_nagisa on 2026/2/15.
//

#ifndef SMART_ENV_UART_IDLE_DMA_H
#define SMART_ENV_UART_IDLE_DMA_H

/* 基础依赖 */
#include "main.h"
#include "usart.h"
#include "FreeRTOS.h"
#include "stream_buffer.h"
#include "semphr.h"
#include <stddef.h>

/* 配置参数 */
#define UART_DMA_RX_BUF_SIZE    256     // DMA 接收缓冲区
#define UART_RX_STREAM_SIZE     2048    // 接收流缓冲区
#define UART_TX_BUF_SIZE        512     // 发送缓冲区

/* 句柄结构 */
typedef struct {
    /* HAL 外设 */
    UART_HandleTypeDef *huart;
    /* 接收相关 */
    uint8_t dma_rx_buf[UART_DMA_RX_BUF_SIZE];
    uint32_t last_dma_pos; // 上次DMA位置
    StreamBufferHandle_t rx_stream; // 接收流缓冲区

    /* 发送相关 */
    uint8_t tx_buf[UART_TX_BUF_SIZE];
    SemaphoreHandle_t tx_mutex; // 发送互斥锁
    SemaphoreHandle_t tx_done; // 发送完成信号

    /* 统计信息 */
    volatile uint32_t rx_total; // 总接收字节
    volatile uint32_t rx_overflow; // 溢出次数
    volatile uint32_t idle_count; // 空闲中断次数
} UartDMA_t;

/* 全局句柄声明 */
extern UartDMA_t g_uart1;

/* API 声明 */
void UartDMA_Init(UartDMA_t *uart, UART_HandleTypeDef *huart);

void UartDMA_DeInit(UartDMA_t *uart);

/* 接收 */
void UartDMA_IdleIRQ(UartDMA_t *uart); // 在 USARTx_IRQHandler 中调用
size_t UartDMA_Read(UartDMA_t *uart, void *buf, size_t len, uint32_t timeout_ms);

size_t UartDMA_Available(UartDMA_t *uart);

void UartDMA_Flush(UartDMA_t *uart);

/* 发送 */
int UartDMA_Send(UartDMA_t *uart, const void *data, size_t len, uint32_t timeout_ms);

void UartDMA_TxCplt(UartDMA_t *uart); // 在 HAL_UART_TxCpltCallback 中调用
int UartDMA_Printf(UartDMA_t *uart, const char *fmt, ...);

#endif
