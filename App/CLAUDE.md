# App 模块文档

[根目录](../CLAUDE.md) > **App**

---

## 变更记录 (Changelog)

### 2026-02-15 23:22:56
- 初始化模块文档

---

## 模块职责

App 模块是应用层的核心，负责 FreeRTOS 任务的创建、管理和业务逻辑实现。包含任务初始化框架和 UART 通信应用示例。

---

## 入口与启动

### 任务初始化流程
```c
// 在 Core/Src/freertos.c 中调用
MX_FREERTOS_Init()
  → task_init()  // App/Task_app.c
    → xTaskCreate(start_task, ...)  // 创建启动任务
      → start_task()
        → xTaskCreate(Task_UartRx, ...)  // 创建 UART 接收任务
        → xTaskCreate(Task_UartTx, ...)  // 创建 UART 发送任务
        → vTaskDelete(StartTask_Handler)  // 删除自身
```

### 启动任务优先级
- `start_task`: 优先级 1（最高，用于初始化后自删除）
- `Task_UartRx`: 优先级 2
- `Task_UartTx`: 优先级 1
- `LED_task`: 优先级 5（已注释，未启用）

---

## 对外接口

### 任务管理 API (`Task_app.h`)
```c
void task_init(void);  // 初始化任务系统，创建启动任务
```

### UART 应用 API (`uart_app.h`)
```c
void Task_UartRx(void *argument);  // UART 接收任务（回显 + 统计）
void Task_UartTx(void *argument);  // UART 发送任务（心跳）
```

### 中断回调（在 `uart_app.c` 中实现）
```c
void USART1_IRQHandler(void);           // USART1 中断处理
void HAL_UART_TxCpltCallback(...);      // UART 发送完成回调
```

---

## 关键依赖与配置

### 依赖模块
- **BSP/uart**: `uart_idle_dma.c` - UART DMA 驱动
- **BSP/LED**: `led.h` - LED 控制宏
- **BSP/delay**: `delay.h` - 延时函数
- **Core**: `main.h`, `usart.h`, `dma.h` - HAL 外设
- **FreeRTOS**: `FreeRTOS.h`, `task.h`, `stream_buffer.h`, `semphr.h`

### 全局对象
```c
// 在 uart_app.c 中定义
extern UART_HandleTypeDef huart1;  // HAL UART 句柄
extern UartDMA_t g_uart1;          // UART DMA 封装句柄
```

### 配置参数（在 `BSP/uart/uart_idle_dma.h`）
```c
#define UART_DMA_RX_BUF_SIZE    256     // DMA 接收缓冲区
#define UART_RX_STREAM_SIZE     2048    // 接收流缓冲区
#define UART_TX_BUF_SIZE        512     // 发送缓冲区
```

---

## 数据模型

### UART DMA 句柄结构
```c
typedef struct {
    UART_HandleTypeDef *huart;          // HAL 外设句柄
    uint8_t dma_rx_buf[256];            // DMA 循环接收缓冲区
    uint32_t last_dma_pos;              // 上次 DMA 位置
    StreamBufferHandle_t rx_stream;     // FreeRTOS 流缓冲区
    uint8_t tx_buf[512];                // 发送缓冲区
    SemaphoreHandle_t tx_mutex;         // 发送互斥锁
    SemaphoreHandle_t tx_done;          // 发送完成信号量
    volatile uint32_t rx_total;         // 总接收字节数
    volatile uint32_t rx_overflow;      // 溢出次数
    volatile uint32_t idle_count;       // 空闲中断次数
} UartDMA_t;
```

---

## 测试与质量

### 功能测试
1. **UART 回显测试**
   - 通过串口助手发送任意数据
   - 验证接收任务是否正确回显 `Echo: <数据>`
   - 检查统计信息输出

2. **心跳测试**
   - 观察串口每秒输出 `Heartbeat: <计数>`
   - 验证任务调度正常

3. **中断处理测试**
   - 发送大量数据验证 DMA 循环接收
   - 检查 `idle_count` 是否递增

### 已知问题
- LED 任务已注释，未启用（可能用于调试）
- 无错误处理机制（如 UART 初始化失败）

### 性能指标
- UART 接收延迟：< 1ms（空闲中断触发）
- 任务切换开销：FreeRTOS 典型值 ~10µs
- 心跳周期：1000ms ± 调度误差

---

## 常见问题 (FAQ)

### Q1: 如何添加新任务？
在 `Task_app.c` 的 `start_task()` 中添加：
```c
xTaskCreate(MyNewTask, "MyTask", 512, NULL, 3, NULL);
```

### Q2: 如何修改 UART 波特率？
在 STM32CubeMX 中修改 USART1 配置，重新生成代码。

### Q3: 为什么 LED 任务被注释？
可能是调试阶段暂时禁用，可根据需要取消注释。

### Q4: 如何增加任务堆栈大小？
修改 `xTaskCreate()` 的第三个参数（单位：字，1 字 = 4 字节）。

### Q5: UART 接收缓冲区满了怎么办？
`rx_overflow` 计数器会递增，考虑增大 `UART_RX_STREAM_SIZE`。

---

## 相关文件清单

```
App/
├── Task_app.c          # 任务初始化与管理
├── Task_app.h          # 任务管理接口
├── uart_app.c          # UART 应用任务实现
├── uart_app.h          # UART 应用接口
└── mydefine.h          # 全局头文件包含（统一依赖管理）
```

### 文件依赖关系
```
mydefine.h (统一包含)
  ├── main.h, gpio.h, usart.h, dma.h (HAL)
  ├── FreeRTOS.h, task.h (RTOS)
  ├── led.h, delay.h, sys.h (BSP)
  └── Task_app.h, uart_app.h (App)

Task_app.c → Task_app.h → mydefine.h
uart_app.c → uart_app.h → mydefine.h
                        → uart_idle_dma.h (BSP)
```

---

## 扩展建议

1. **错误处理**: 添加任务创建失败检查
2. **日志系统**: 集成 printf 重定向或 RTT
3. **命令解析**: 实现简单的 AT 命令解析器
4. **数据协议**: 定义结构化的通信协议（如 JSON/Protobuf）
5. **看门狗**: 添加任务监控与系统复位机制
