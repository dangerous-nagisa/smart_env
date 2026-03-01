/* ==================== uart_idle_dma.c ==================== */
#include "uart_idle_dma.h"
#include <string.h>
#include <stdarg.h>
#include <stdio.h>

/* ================================================================
 *                         初始化
 * ================================================================ */
void UartDMA_Init(UartDMA_t *uart, UART_HandleTypeDef *huart) {
    uart->huart = huart;
    uart->last_dma_pos = 0;
    uart->rx_total = 0;
    uart->rx_overflow = 0;
    uart->idle_count = 0;

    /* 创建 StreamBuffer：2KB 缓冲区，1 字节触发唤醒 */
    uart->rx_stream = xStreamBufferCreate(UART_RX_STREAM_SIZE, 1);
    configASSERT(uart->rx_stream != NULL);

    /* 创建发送同步对象 */
    uart->tx_mutex = xSemaphoreCreateMutex();
    uart->tx_done = xSemaphoreCreateBinary();
    configASSERT(uart->tx_mutex && uart->tx_done);

    /* 清空缓冲区 */
    memset(uart->dma_rx_buf, 0, UART_DMA_RX_BUF_SIZE);

    /* ★★★ 关键步骤 ★★★ */
    /* 1. 使能 UART 空闲中断 */
    __HAL_UART_ENABLE_IT(huart, UART_IT_IDLE);

    /* 2. 启动 DMA 循环接收 */
    HAL_UART_Receive_DMA(huart, uart->dma_rx_buf, UART_DMA_RX_BUF_SIZE);
}

void UartDMA_DeInit(UartDMA_t *uart) {
    /* 停止 DMA */
    HAL_UART_DMAStop(uart->huart);

    /* 删除 FreeRTOS 对象 */
    vStreamBufferDelete(uart->rx_stream);
    vSemaphoreDelete(uart->tx_mutex);
    vSemaphoreDelete(uart->tx_done);
}

/* ================================================================
 *                    空闲中断处理（接收核心）
 *
 *  工作流程：
 *
 *  1. UART 总线空闲（一帧数据接收完毕）
 *       ↓
 *  2. 触发 IDLE 中断
 *       ↓
 *  3. 读取 DMA 当前位置，计算新接收数据长度
 *       ↓
 *  4. 将数据从 DMA 缓冲区拷贝到 StreamBuffer
 *       ↓
 *  5. StreamBuffer 自动唤醒等待的任务
 *
 * ================================================================ */
void UartDMA_IdleIRQ(UartDMA_t *uart) {
    UART_HandleTypeDef *huart = uart->huart;

    /* 检查空闲标志 */
    if (__HAL_UART_GET_FLAG(huart, UART_FLAG_IDLE) == RESET) {
        return;
    }

    /* 清除空闲中断标志 */
    __HAL_UART_CLEAR_IDLEFLAG(huart);


    uart->idle_count++;

    /* -------- 计算新接收数据 -------- */
    /*
     *  DMA 循环模式原理：
     *
     *  DMA Buffer [0 .................... 255]
     *              ↑                      ↑
     *           写入头               DMA 当前位置
     *
     *  DMA 从头开始写，写满后自动回到 0
     *
     *  __HAL_DMA_GET_COUNTER() 返回：剩余未传输的数据量
     *  当前位置 = BUFFER_SIZE - 剩余量
     */
    uint32_t dma_remain = __HAL_DMA_GET_COUNTER(huart->hdmarx);
    uint32_t curr_pos = UART_DMA_RX_BUF_SIZE - dma_remain;
    uint32_t last_pos = uart->last_dma_pos;

    uint32_t recv_len;

    if (curr_pos >= last_pos) {
        /* 情况 A: 未回绕
         *
         *  [.....★★★★★★★.....]
         *        ↑        ↑
         *      last     curr
         */
        recv_len = curr_pos - last_pos;
    } else {
        /* 情况 B: 回绕
         *
         *  [★★★★.........★★★★]
         *       ↑        ↑
         *     curr     last
         *
         *  新数据分两段：
         *    [last ... 255] + [0 ... curr]
         */
        recv_len = (UART_DMA_RX_BUF_SIZE - last_pos) + curr_pos;
    }

    if (recv_len == 0) {
        return;
    }

    /* -------- 写入 StreamBuffer -------- */

    // 记录是否需要上下文切换
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    size_t sent = 0;

    if (curr_pos >= last_pos) {
        /* 连续数据，一次发送 */
        sent = xStreamBufferSendFromISR(
            uart->rx_stream,
            &uart->dma_rx_buf[last_pos],
            recv_len,
            &xHigherPriorityTaskWoken
        );
    } else {
        /* 分段数据，两次发送 */
        uint32_t part1_len = UART_DMA_RX_BUF_SIZE - last_pos;
        uint32_t part2_len = curr_pos;

        sent = xStreamBufferSendFromISR(
            uart->rx_stream,
            &uart->dma_rx_buf[last_pos],
            part1_len,
            &xHigherPriorityTaskWoken
        );

        sent += xStreamBufferSendFromISR(
            uart->rx_stream,
            &uart->dma_rx_buf[0],
            part2_len,
            &xHigherPriorityTaskWoken
        );
    }

    /* 统计 */
    uart->rx_total += sent;
    if (sent < recv_len) {
        uart->rx_overflow++;
    }

    /* 更新位置 */
    uart->last_dma_pos = curr_pos;

    /* 如果唤醒了高优先级任务，触发上下文切换 */
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

/* ================================================================
 *                        接收 API
 * ================================================================ */

/**
 * @brief  读取数据（阻塞）
 *
 * @param  buf: 接收缓冲区
 * @param  len: 期望读取的最大字节数
 * @param  timeout_ms: 超时时间（毫秒），portMAX_DELAY = 永久等待
 * @return 实际读取字节数，0 表示超时
 */
size_t UartDMA_Read(UartDMA_t *uart, void *buf, size_t len, uint32_t timeout_ms) {
    return xStreamBufferReceive(
        uart->rx_stream,
        buf,
        len,
        pdMS_TO_TICKS(timeout_ms)
    );
}

/**
 * @brief  获取缓冲区可读字节数（不阻塞）
 */
size_t UartDMA_Available(UartDMA_t *uart) {
    return xStreamBufferBytesAvailable(uart->rx_stream);
}

/**
 * @brief  清空接收缓冲区
 */
void UartDMA_Flush(UartDMA_t *uart) {
    xStreamBufferReset(uart->rx_stream);
}

/* ================================================================
 *                        发送 API
 * ================================================================ */

/**
 * @brief  DMA 发送数据（线程安全）
 *
 * @param  data: 发送数据指针
 * @param  len: 数据长度
 * @param  timeout_ms: 超时时间
 * @return 0=成功, -1=失败, -2=超时
 */
int UartDMA_Send(UartDMA_t *uart, const void *data, size_t len, uint32_t timeout_ms) {
    if (len == 0 || len > UART_TX_BUF_SIZE) {
        return -1; // 参数错误
    }

    /* 获取发送互斥锁（保证多任务发送安全）*/
    if (xSemaphoreTake(uart->tx_mutex, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return -2; // 超时
    }

    /* 复制到内部缓冲区（避免用户数据被修改）*/
    memcpy(uart->tx_buf, data, len);

    /* 启动 DMA 发送 */
    HAL_StatusTypeDef status = HAL_UART_Transmit_DMA(uart->huart, uart->tx_buf, len);

    if (status != HAL_OK) {
        xSemaphoreGive(uart->tx_mutex);
        return -1;
    }

    /* 等待发送完成 */
    if (xSemaphoreTake(uart->tx_done, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        HAL_UART_AbortTransmit(uart->huart); // 超时则中止发送
        xSemaphoreGive(uart->tx_mutex);
        return -2;
    }

    xSemaphoreGive(uart->tx_mutex);
    return 0; // 成功
}

/**
 * @brief  发送完成回调（由 HAL_UART_TxCpltCallback 调用）
 */
void UartDMA_TxCplt(UartDMA_t *uart) {
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xSemaphoreGiveFromISR(uart->tx_done, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

/**
 * @brief  格式化发送（类似 printf）
 */
int UartDMA_Printf(UartDMA_t *uart, const char *fmt, ...) {
    char buffer[256];
    va_list args;

    va_start(args, fmt);
    int len = vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);

    if (len > 0) {
        return UartDMA_Send(uart, buffer, len, 1000);
    }

    return -1;
}
