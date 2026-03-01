# BSP 模块文档

[根目录](../CLAUDE.md) > **BSP**

---

## 变更记录 (Changelog)

### 2026-02-15 23:22:56
- 初始化模块文档

---

## 模块职责

BSP (Board Support Package) 是板级支持包，提供硬件抽象层，封装底层驱动为上层应用提供简洁的 API。包含 LED 控制、UART DMA 通信、系统延时等基础驱动。

---

## 子模块结构

```
BSP/
├── LED/              # LED 驱动（GPIO 控制）
├── uart/             # UART DMA + 空闲中断驱动
├── delay/            # 系统延时函数
└── sys/              # 系统工具函数
```

---

## LED 驱动 (`BSP/LED/`)

### 功能描述
提供 LED0 (红色) 和 LED1 (绿色) 的宏定义控制接口。

### 硬件配置
- **LED0**: PB1 (红色)
- **LED1**: PB0 (绿色)

### API 接口
```c
// 宏定义控制
LED0(1);              // 点亮 LED0
LED0(0);              // 熄灭 LED0
LED0_TOGGLE();        // 翻转 LED0

LED1(1);              // 点亮 LED1
LED1(0);              // 熄灭 LED1
LED1_TOGGLE();        // 翻转 LED1
```

### 使用示例
```c
#include "led.h"

void LED_task(void *pvParameters) {
    for (;;) {
        LED0_TOGGLE();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
```

---

## UART DMA 驱动 (`BSP/uart/`)

### 功能描述
基于 DMA 循环接收 + UART 空闲中断的高效串口驱动，集成 FreeRTOS StreamBuffer 实现零拷贝数据传输。

### 核心特性
- **DMA 循环接收**: 无需 CPU 干预，自动接收数据
- **空闲中断触发**: 一帧数据接收完毕立即处理
- **StreamBuffer 缓冲**: 任务间高效数据传递
- **线程安全**: 发送使用互斥锁保护
- **统计信息**: 接收字节数、溢出次数、中断次数

### 工作原理
```
UART 接收数据
  ↓ (DMA 自动搬运)
DMA 循环缓冲区 [256 字节]
  ↓ (空闲中断触发)
UartDMA_IdleIRQ() 计算新数据长度
  ↓ (从 ISR 写入)
StreamBuffer [2048 字节]
  ↓ (任务阻塞读取)
应用层任务 (Task_UartRx)
```

### API 接口
```c
// 初始化与反初始化
void UartDMA_Init(UartDMA_t *uart, UART_HandleTypeDef *huart);
void UartDMA_DeInit(UartDMA_t *uart);

// 接收 API
void UartDMA_IdleIRQ(UartDMA_t *uart);  // 在中断中调用
size_t UartDMA_Read(UartDMA_t *uart, void *buf, size_t len, uint32_t timeout_ms);
size_t UartDMA_Available(UartDMA_t *uart);
void UartDMA_Flush(UartDMA_t *uart);

// 发送 API
int UartDMA_Send(UartDMA_t *uart, const void *data, size_t len, uint32_t timeout_ms);
void UartDMA_TxCplt(UartDMA_t *uart);  // 在发送完成回调中调用
int UartDMA_Printf(UartDMA_t *uart, const char *fmt, ...);
```

### 使用示例
```c
// 1. 初始化（在 main.c 中）
UartDMA_Init(&g_uart1, &huart1);

// 2. 中断处理（在 stm32f7xx_it.c 或 uart_app.c）
void USART1_IRQHandler(void) {
    UartDMA_IdleIRQ(&g_uart1);
    HAL_UART_IRQHandler(&huart1);
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART1) {
        UartDMA_TxCplt(&g_uart1);
    }
}

// 3. 任务中使用
void Task_UartRx(void *argument) {
    uint8_t buf[128];
    size_t len;

    for (;;) {
        len = UartDMA_Read(&g_uart1, buf, sizeof(buf), portMAX_DELAY);
        if (len > 0) {
            // 处理接收数据
            UartDMA_Printf(&g_uart1, "Received: %d bytes\r\n", len);
        }
    }
}
```

### 配置参数
```c
#define UART_DMA_RX_BUF_SIZE    256     // DMA 缓冲区大小
#define UART_RX_STREAM_SIZE     2048    // StreamBuffer 大小
#define UART_TX_BUF_SIZE        512     // 发送缓冲区大小
```

### 性能指标
- **接收延迟**: < 1ms（空闲中断触发）
- **吞吐量**: 取决于波特率（115200 bps ≈ 11.5 KB/s）
- **CPU 占用**: 极低（DMA 自动搬运）

---

## 延时驱动 (`BSP/delay/`)

### 功能描述
基于 DWT (Data Watchpoint and Trace) 周期计数器的精确延时函数，支持微秒和毫秒级延时。

### 实现原理
```
delay_init(216)
  ├── 配置 SysTick 为 FreeRTOS tick 源
  └── 初始化 DWT->CYCCNT 周期计数器

delay_us(nus)
  └── 读取 DWT->CYCCNT, 忙等直到经过 nus * sysclk 个周期
      （216MHz 下精度 ≈ 4.6ns, 不依赖 SysTick, RTOS 安全）

delay_ms(nms)
  └── 循环调用 delay_us(1000)
```

### 核心特性
- **DWT 周期计数**: 利用 Cortex-M7 内置硬件计数器，精度达 CPU 时钟周期级
- **RTOS 安全**: 不依赖 SysTick->VAL 轮询，不受 FreeRTOS tick 中断影响
- **零资源占用**: 无需额外定时器外设
- **任务/中断通用**: 可在任务、中断、初始化阶段安全使用

### API 接口
```c
void delay_init(uint16_t sysclk);  // 初始化 SysTick + DWT（传入系统时钟 MHz）
void delay_us(uint32_t nus);       // 微秒延时（DWT, 最大 ~19.8s @216MHz）
void delay_ms(uint16_t nms);       // 毫秒延时（基于 delay_us）
```

### 使用示例
```c
// 在 main.c 中初始化（仅一次）
delay_init(216);  // 216 MHz 系统时钟

// 微秒级延时（IIC 时序、LCD 时序等）
delay_us(2);      // 精确延时 2us
delay_us(100);    // 精确延时 100us

// 毫秒级延时（初始化阶段）
delay_ms(50);     // 延时 50ms
```

### 注意事项
- 在 FreeRTOS 任务中，毫秒级延时应优先使用 `vTaskDelay()` 避免阻塞调度器
- `delay_us()` 是忙等实现，适用于短延时（IIC/SPI 时序、外设初始化等）
- `delay_ms()` 内部循环调用 `delay_us(1000)`，长延时会阻塞当前任务
- DWT->CYCCNT 为 32 位计数器，216MHz 下约 19.8 秒溢出回绕，单次延时不要超过此值

### 演进历史
| 版本 | 实现方式 | 问题 |
|------|---------|------|
| V1.0 (原始) | SysTick->VAL 轮询 | FreeRTOS 下 tick 中断打断轮询导致死循环 (BUG-3/6) |
| V2.0 (当前) | DWT->CYCCNT 周期计数 | 无已知问题，RTOS 安全 |

---

## 系统工具 (`BSP/sys/`)

### 功能描述
提供系统级工具函数（具体实现需查看源码）。

### 文件清单
- `sys.h` / `sys.c`

---

## 测试与质量

### 单元测试建议
1. **LED 驱动**: 验证 GPIO 状态切换
2. **UART DMA**:
   - 测试循环接收（发送 > 256 字节数据）
   - 测试空闲中断触发时机
   - 测试 StreamBuffer 溢出处理
3. **延时精度**: 使用示波器测量实际延时

### 已知限制
- UART DMA 驱动仅支持单个 UART 实例（可扩展）
- 延时函数在高负载下精度可能下降

---

## 常见问题 (FAQ)

### Q1: 如何添加新的 UART 实例？
1. 在 STM32CubeMX 中配置新 UART
2. 定义新的 `UartDMA_t` 全局变量
3. 在中断处理函数中调用对应的 `UartDMA_IdleIRQ()`

### Q2: UART 接收数据丢失怎么办？
- 检查 `rx_overflow` 计数器
- 增大 `UART_RX_STREAM_SIZE`
- 提高接收任务优先级

### Q3: 如何调试 DMA 接收？
- 在 `UartDMA_IdleIRQ()` 中设置断点
- 检查 `curr_pos` 和 `last_pos` 的值
- 使用逻辑分析仪监控 UART 信号

### Q4: 延时函数不准确？
- 确认 `delay_init()` 传入的时钟频率正确
- 检查系统时钟配置（HSI/HSE/PLL）

---

## 相关文件清单

```
BSP/
├── LED/
│   ├── led.c           # LED 驱动实现（当前为空，仅宏定义）
│   └── led.h           # LED 宏定义与接口
├── uart/
│   ├── uart_idle_dma.c # UART DMA 驱动实现
│   └── uart_idle_dma.h # UART DMA 接口与配置
├── delay/
│   ├── delay.c         # 延时函数实现
│   └── delay.h         # 延时函数接口
└── sys/
    ├── sys.c           # 系统工具实现
    └── sys.h           # 系统工具接口
```

---

## 扩展建议

1. **多 UART 支持**: 抽象 UART 驱动为通用接口
2. **DMA 错误处理**: 添加 DMA 传输错误检测
3. **环形缓冲区**: 为其他外设提供通用环形缓冲区实现
4. **SPI/I2C 驱动**: 添加其他外设的 BSP 驱动
5. **电源管理**: 添加低功耗模式支持
