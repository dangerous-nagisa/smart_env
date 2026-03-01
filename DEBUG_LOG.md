# Debug 日志

## 2026-02-16

### BUG-1: stream_buffer.h 编译报错 unknown type name 'TickType_t'

**现象**: 编译 `stm32f7xx_it.c` 时报错，`stream_buffer.h` 中 `TickType_t`、`BaseType_t` 等类型未定义。

**原因**: `uart_idle_dma.h` 直接包含了 `stream_buffer.h` 和 `semphr.h`，但没有先包含 `FreeRTOS.h`。FreeRTOS 要求 `FreeRTOS.h` 必须在所有其他 FreeRTOS 头文件之前包含，因为基础类型定义在其中。

**修复**: 在 `BSP/uart/uart_idle_dma.h` 中，在 `stream_buffer.h` 和 `semphr.h` 之前加上 `#include "FreeRTOS.h"`。

---

### BUG-2: 系统卡死在 prvTaskExitError

**现象**: 程序运行后卡死在 FreeRTOS 的 `prvTaskExitError()` 函数中。

**原因**: `EBTN_task` 函数体没有 `for(;;)` 死循环，执行完一次 `ebtn_APP_Process()` + `vTaskDelay(10)` 后就 return 了。FreeRTOS 任务函数不允许返回。

**修复**: 在 `App/Task_app.c` 的 `EBTN_task` 中用 `for(;;)` 包裹任务逻辑。

```c
// 修复前
void EBTN_task(void *pvParameters) {
    ebtn_APP_Process();
    vTaskDelay(10);
}

// 修复后
void EBTN_task(void *pvParameters) {
    for (;;) {
        ebtn_APP_Process();
        vTaskDelay(10);
    }
}
```

---

### BUG-3: 系统卡死在 delay_ms(50)

**现象**: `Sensor_task` 中调用 `ap3216c_init()` → `delay_ms(50)` 时系统卡死。

**原因**: `delay_ms` → `delay_us` 是通过轮询 `SysTick->VAL` 实现的忙等。FreeRTOS 也在用 SysTick 做 tick 中断，当 SysTick 中断在轮询过程中触发并导致任务切换时，`told`/`tnow` 的差值计算会出错，导致死循环。

**修复**: 在 `BSP/AP3216C/ap3216c.c` 中将 `delay_ms(50)` 替换为 `vTaskDelay(pdMS_TO_TICKS(50))`，同时将 `#include "delay.h"` 替换为 `#include "FreeRTOS.h"` 和 `#include "task.h"`。

**教训**: 在 FreeRTOS 任务中，毫秒级延时应使用 `vTaskDelay()`，`delay_us` 仅用于微秒级短延时（如 IIC 时序）。

---

### BUG-4: AP3216C 传感器读取值固定不变

**现象**: 串口输出 `IR: 0, PS: 42405, ALS: 32649`，PS 和 ALS 值始终不变，IR 有微小变化。

**原因（共两个）**:

1. **传感器未初始化**: `Sensor_task` 循环中直接调用 `ap3216c_read_data()` 但从未调用 `ap3216c_init()`，传感器处于默认状态。

2. **队列元素大小不匹配（根本原因）**: `xQueueCreate(20, sizeof(uint16_t))` 创建的队列每个元素只有 2 字节，但实际发送的是 `SensorData_t`（含 ir/ps/als 三个 uint16_t，共 6 字节）。`xQueueSend` 只拷贝了前 2 字节（IR），`xQueueReceive` 端读到的 PS 和 ALS 是内存垃圾。

**修复**:
- 在 `Sensor_task` 循环前加上 `ap3216c_init()` 调用
- 在 `Task_app.c` 中加上 `#include "ap3216c.h"`
- 将 `xQueueCreate(20, sizeof(uint16_t))` 改为 `xQueueCreate(20, sizeof(SensorData_t))`

---

### BUG-5: IIC 软件模拟时序被 RTOS 打断

**现象**: 传感器初始化成功但读取数据异常（在修复 BUG-4 队列问题之前观察到）。

**原因**: 软件模拟 IIC 的 `iic_delay()` 调用 `delay_us(2)` 期间，FreeRTOS 任务切换可能打断 IIC 时序，导致通信错误。

**修复**: 在 `ap3216c_write_one_byte` 和 `ap3216c_read_one_byte` 中用 `taskENTER_CRITICAL()` / `taskEXIT_CRITICAL()` 包裹整个 IIC 通信过程，防止任务切换打断时序。

```c
uint8_t ap3216c_read_one_byte(uint8_t reg) {
    uint8_t res;
    taskENTER_CRITICAL();
    // ... IIC 通信 ...
    taskEXIT_CRITICAL();
    return res;
}
```

---

## 2026-02-24

### BUG-6: LCD 初始化卡死

**现象**: `LCD_task` 中调用 `LCD_Init()` 时系统卡死，LCD 无法正常初始化。

**原因**: 与 BUG-3 同类问题。`LCD_Init()` 内部使用了 `delay_ms()` 和 `delay_us()`，这两个函数通过轮询 `SysTick->VAL` 实现忙等。在 FreeRTOS 任务上下文中，SysTick 中断触发任务切换会打断轮询计数，导致死循环卡死。

**修复**: 在 `BSP/LCD/lcd.c` 中做了两处替换：
1. **毫秒级延时**: `delay_ms(50)` → `HAL_Delay(50)`（HAL_Delay 基于 SysTick 中断计数，不受任务切换影响）
2. **微秒级延时**: `delay_us()` → 自定义 `lcd_delay_us()`（基于 CPU 循环忙等，不依赖 SysTick）

```c
// 新增的 LCD 专用微秒延时（不依赖 SysTick）
static void lcd_delay_us(uint32_t us) {
    volatile uint32_t count = us * 54; // 216MHz / 4 cycles per loop ≈ 54
    while (count--) {
        __NOP();
    }
}
```

**教训**: 在 FreeRTOS 环境中，所有基于 SysTick 轮询的延时函数（`delay_us`/`delay_ms`）都不安全。替代方案：
- 毫秒级：`HAL_Delay()` 或 `vTaskDelay()`
- 微秒级：基于 CPU 循环的忙等（如 `lcd_delay_us`），或使用硬件定时器

---

## 经验总结

| 类别 | 要点 |
|------|------|
| FreeRTOS 头文件 | `FreeRTOS.h` 必须在其他 FreeRTOS 头文件之前包含 |
| FreeRTOS 任务 | 任务函数必须是死循环（`for(;;)`），不能 return |
| 延时函数 | 任务中毫秒级延时用 `vTaskDelay()`，不要用忙等 `delay_ms()` |
| 软件 IIC | 在 RTOS 环境中需要临界区保护时序完整性 |
| FreeRTOS 队列 | `xQueueCreate` 的元素大小必须与实际发送/接收的数据类型大小一致 |
