# Core 模块文档

[根目录](../CLAUDE.md) > **Core**

---

## 变更记录 (Changelog)

### 2026-02-15 23:22:56
- 初始化模块文档

---

## 模块职责

Core 模块是 STM32CubeMX 自动生成的系统核心代码，包含系统初始化、外设配置、中断处理和 FreeRTOS 集成。这是整个项目的硬件抽象层基础。

---

## 入口与启动

### 系统启动流程
```
Reset → startup_stm32f767xx.s (汇编启动代码)
  ↓
SystemInit() (system_stm32f7xx.c)
  ↓
main() (main.c)
  ↓
MPU_Config()              # 配置内存保护单元
SCB_EnableICache()        # 启用指令缓存
SCB_EnableDCache()        # 启用数据缓存
HAL_Init()                # HAL 库初始化
SystemClock_Config()      # 配置系统时钟 216MHz
MX_GPIO_Init()            # GPIO 初始化
MX_DMA_Init()             # DMA 初始化
MX_USART1_UART_Init()     # USART1 初始化
delay_init(216)           # 延时初始化
UartDMA_Init(&g_uart1, &huart1)  # UART DMA 初始化
  ↓
osKernelInitialize()      # FreeRTOS 内核初始化
MX_FREERTOS_Init()        # FreeRTOS 对象创建
  ↓
osKernelStart()           # 启动调度器（不再返回）
```

### 关键初始化函数
```c
void SystemClock_Config(void);     // 时钟树配置
void MPU_Config(void);             // MPU 配置
void MX_GPIO_Init(void);           // GPIO 初始化
void MX_DMA_Init(void);            // DMA 初始化
void MX_USART1_UART_Init(void);    // USART1 初始化
void MX_FREERTOS_Init(void);       // FreeRTOS 初始化
```

---

## 对外接口

### 系统级 API
```c
void Error_Handler(void);          // 错误处理（死循环）
```

### 外设初始化 API（在对应 .c 文件中）
```c
// gpio.c
void MX_GPIO_Init(void);

// dma.c
void MX_DMA_Init(void);

// usart.c
void MX_USART1_UART_Init(void);

// freertos.c
void MX_FREERTOS_Init(void);
void StartDefaultTask(void *argument);  // 默认任务（未使用）
```

### 中断处理函数（在 `stm32f7xx_it.c`）
```c
void NMI_Handler(void);
void HardFault_Handler(void);
void MemManage_Handler(void);
void BusFault_Handler(void);
void UsageFault_Handler(void);
void DebugMon_Handler(void);
void TIM6_DAC_IRQHandler(void);        // FreeRTOS 时基
void DMA2_Stream2_IRQHandler(void);    // USART1 RX DMA
void DMA2_Stream7_IRQHandler(void);    // USART1 TX DMA
void USART1_IRQHandler(void);          // USART1 中断
```

---

## 关键依赖与配置

### 时钟配置
```c
// SystemClock_Config() 配置
HSI (16 MHz)
  ↓ PLL
  × 216 / 8 = 216 MHz (SYSCLK)
  ↓
AHB Prescaler = 1  → HCLK = 216 MHz
APB1 Prescaler = 4 → PCLK1 = 54 MHz
APB2 Prescaler = 2 → PCLK2 = 108 MHz
```

### DMA 配置
```c
// DMA2 Stream2: USART1_RX
Direction: Peripheral to Memory
Mode: Circular (循环模式)
Priority: High
Data Width: Byte

// DMA2 Stream7: USART1_TX
Direction: Memory to Peripheral
Mode: Normal (单次模式)
Priority: Medium
Data Width: Byte
```

### USART1 配置
```c
Baudrate: 115200 bps
Word Length: 8 Bits
Stop Bits: 1
Parity: None
Mode: TX + RX
Hardware Flow Control: None
```

### FreeRTOS 配置（`FreeRTOSConfig.h`）
```c
configCPU_CLOCK_HZ: 216000000
configTICK_RATE_HZ: 1000 (1ms tick)
configMAX_PRIORITIES: 56
configMINIMAL_STACK_SIZE: 128 words
configTOTAL_HEAP_SIZE: 15360 bytes (heap_4.c)
```

---

## 数据模型

### 外设句柄（全局变量）
```c
// usart.c
UART_HandleTypeDef huart1;

// dma.c
DMA_HandleTypeDef hdma_usart1_rx;
DMA_HandleTypeDef hdma_usart1_tx;

// freertos.c
osThreadId_t defaultTaskHandle;
```

### MPU 配置
```c
// Region 0: 外部 SRAM (0x60000000, 256MB)
AccessPermission: Full Access
IsBufferable: Not Bufferable

// Region 1: 外部 SDRAM (0xC0000000, 32MB)
AccessPermission: Full Access
IsCacheable: Cacheable
```

---

## 测试与质量

### 硬件测试
1. **时钟验证**: 使用示波器测量 MCO 输出
2. **UART 回环**: 短接 TX/RX 测试
3. **DMA 传输**: 验证 DMA 计数器递减

### 中断优先级
```c
// NVIC 优先级分组: NVIC_PRIORITYGROUP_4 (4 bits preemption)
TIM6_DAC_IRQn: 15 (最低，FreeRTOS 时基)
USART1_IRQn: 5
DMA2_Stream2_IRQn: 5
DMA2_Stream7_IRQn: 5
```

### 调试技巧
- 在 `Error_Handler()` 设置断点捕获错误
- 使用 SWO 输出 `printf` 日志
- 检查 `HAL_GetTick()` 验证时基正常

---

## 常见问题 (FAQ)

### Q1: 如何修改系统时钟？
在 STM32CubeMX 中修改 RCC 配置，重新生成代码。

### Q2: 如何添加新外设？
1. 在 STM32CubeMX 中启用外设
2. 生成代码（保留 USER CODE 区域）
3. 在 `CMakeLists.txt` 中添加新生成的 `.c` 文件

### Q3: FreeRTOS 堆内存不足怎么办？
修改 `FreeRTOSConfig.h` 中的 `configTOTAL_HEAP_SIZE`。

### Q4: 为什么 `defaultTask` 未使用？
项目使用自定义任务初始化（`task_init()`），默认任务被忽略。

### Q5: 如何启用 SWO 日志？
1. 配置 SYS → Debug: Serial Wire
2. 在代码中实现 `_write()` 重定向到 ITM
3. 在调试器中启用 SWO Viewer

---

## 相关文件清单

```
Core/
├── Inc/
│   ├── main.h                      # 主头文件
│   ├── stm32f7xx_hal_conf.h        # HAL 配置
│   ├── stm32f7xx_it.h              # 中断处理声明
│   ├── FreeRTOSConfig.h            # FreeRTOS 配置
│   ├── gpio.h                      # GPIO 接口
│   ├── dma.h                       # DMA 接口
│   └── usart.h                     # USART 接口
└── Src/
    ├── main.c                      # 主程序入口
    ├── stm32f7xx_it.c              # 中断处理实现
    ├── stm32f7xx_hal_msp.c         # HAL MSP 回调
    ├── stm32f7xx_hal_timebase_tim.c # HAL 时基（TIM6）
    ├── system_stm32f7xx.c          # 系统初始化
    ├── gpio.c                      # GPIO 初始化
    ├── dma.c                       # DMA 初始化
    ├── usart.c                     # USART 初始化
    ├── freertos.c                  # FreeRTOS 初始化
    ├── syscalls.c                  # 系统调用（newlib）
    └── sysmem.c                    # 内存管理（newlib）
```

---

## 用户代码保护区域

STM32CubeMX 使用以下标记保护用户代码：
```c
/* USER CODE BEGIN <section> */
// 用户代码在此区域内不会被覆盖
/* USER CODE END <section> */
```

### 常用区域
- `USER CODE BEGIN Includes`: 包含自定义头文件
- `USER CODE BEGIN 0`: 私有用户代码
- `USER CODE BEGIN 2`: 外设初始化后的用户代码
- `USER CODE BEGIN 3`: 主循环内的用户代码

---

## 扩展建议

1. **错误处理增强**: 在 `Error_Handler()` 中添加日志输出
2. **看门狗**: 启用 IWDG 防止系统挂死
3. **低功耗**: 配置 Sleep/Stop 模式
4. **外部中断**: 添加按键或传感器中断
5. **RTC**: 启用实时时钟用于时间戳
