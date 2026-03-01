# DWT 延时实现原理与设计笔记

## 1. 问题背景

### 原始方案：SysTick 轮询

原始 `delay_us()` 通过轮询 `SysTick->VAL` 寄存器实现延时：

```c
// 旧实现（已废弃）
void delay_us(uint32_t nus) {
    uint32_t ticks = nus * g_fac_us;
    uint32_t told = SysTick->VAL;
    uint32_t tcnt = 0;
    while (1) {
        uint32_t tnow = SysTick->VAL;
        if (tnow < told)
            tcnt += told - tnow;       // SysTick 递减计数
        else
            tcnt += reload - tnow + told; // 计数器回绕
        told = tnow;
        if (tcnt >= ticks) break;
    }
}
```

### 为什么在 FreeRTOS 下会卡死

```
时间线：
  told=1000  tnow=500  → tcnt += 500 ✓ 正常

  told=500   [SysTick 中断触发 → FreeRTOS 任务切换 → 其他任务运行]
             [...经过很长时间...]
             [切回本任务]
             tnow=800  → tnow > told → tcnt += reload - 800 + 500
                          ↑ 这个值远大于实际经过的时间，但更严重的是
                            如果恰好在 reload 边界附近，计算可能永远
                            无法满足 tcnt >= ticks 的退出条件
```

核心矛盾：SysTick 同时被 FreeRTOS（tick 中断）和 delay_us（轮询 VAL）使用，
两者对 SysTick 的使用方式互相冲突。

---

## 2. DWT 硬件原理

### 什么是 DWT

DWT (Data Watchpoint and Trace) 是 ARM Cortex-M 内核的调试组件之一，
属于 CoreSight 调试架构的一部分。

```
Cortex-M7 内核调试组件：
├── CoreDebug    - 调试控制（断点、单步等）
├── DWT          - 数据观察点与跟踪
│   ├── CYCCNT   - 32位 CPU 周期计数器 ← 我们用这个
│   ├── COMP0~3  - 数据观察点比较器
│   └── ...
├── ITM          - 指令跟踪宏单元
└── ETM          - 嵌入式跟踪宏单元
```

### DWT->CYCCNT 寄存器

| 属性 | 说明 |
|------|------|
| 宽度 | 32 位 |
| 计数源 | CPU 核心时钟（HCLK），每个 CPU 周期 +1 |
| 频率 | 与 CPU 同频，STM32F767 为 216 MHz |
| 精度 | 1 / 216MHz ≈ 4.63 ns |
| 溢出周期 | 2^32 / 216000000 ≈ 19.88 秒 |
| 特点 | 自由运行，溢出后自动回绕到 0，不产生中断 |

与 SysTick 的对比：

```
SysTick:
  - 24 位递减计数器（最大值 16,777,215）
  - 到 0 后重载并触发中断
  - FreeRTOS 用它做 tick 源 → 被占用
  - 轮询 VAL 会被 tick 中断打断

DWT->CYCCNT:
  - 32 位递增计数器（最大值 4,294,967,295）
  - 自由运行，溢出回绕，不触发中断
  - 独立于 SysTick，不被任何中断/RTOS 机制使用
  - 轮询完全安全
```

---

## 3. 代码实现详解

### 3.1 初始化

```c
void delay_init(uint16_t sysclk) {
    // ...SysTick 配置（给 FreeRTOS 用）...

    g_fac_us = sysclk;  // 216MHz → g_fac_us = 216

    // 第一步：使能 DWT 模块的访问权限
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    //
    // DEMCR (Debug Exception and Monitor Control Register)
    // Bit 24: TRCENA - 全局使能 DWT/ITM/ETM 等跟踪组件
    // 不设置这一位，后续对 DWT 寄存器的写入会被忽略

    // 第二步：清零周期计数器
    DWT->CYCCNT = 0;
    //
    // 不是必须的，但清零后方便调试观察

    // 第三步：启动周期计数
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    //
    // DWT->CTRL Bit 0: CYCCNTENA - 使能 CYCCNT 计数器
    // 设置后 CYCCNT 开始每个 CPU 周期 +1
}
```

寄存器地址映射（参考 ARM Cortex-M7 TRM）：

```
地址            寄存器              用途
0xE000EDFC     CoreDebug->DEMCR   调试异常与监控控制
0xE0001000     DWT->CTRL          DWT 控制寄存器
0xE0001004     DWT->CYCCNT        CPU 周期计数器
```

### 3.2 微秒延时

```c
void delay_us(uint32_t nus) {
    uint32_t ticks = nus * g_fac_us;       // 计算需要等待的周期数
    taskENTER_CRITICAL();                   // 屏蔽 RTOS 管理的中断，阻止任务切换
    uint32_t start = DWT->CYCCNT;          // 记录起始周期数
    while ((DWT->CYCCNT - start) < ticks); // 忙等直到经过足够周期
    taskEXIT_CRITICAL();                    // 恢复中断屏蔽
}
```

为什么要阻止调度：
- `delay_us` 用于硬件时序（IIC、SPI、LCD），精度是第一优先级
- 如果不阻止调度，FreeRTOS tick 中断会触发任务切换，导致实际延时远大于预期
- 微秒级延时极短（2us = 432 cycles），阻止调度的影响可以忽略

为什么用 `taskENTER_CRITICAL` 而非 `__disable_irq`：

```
__disable_irq() (PRIMASK):
  - 屏蔽所有中断（除 NMI 和 HardFault）
  - 过于暴力，连与 RTOS 无关的高优先级中断也被屏蔽

taskENTER_CRITICAL() (BASEPRI):
  - 只屏蔽优先级 >= configMAX_SYSCALL_INTERRUPT_PRIORITY 的中断
  - SysTick、PendSV 等 RTOS 中断被屏蔽 → 不会任务切换 ✓
  - 高优先级中断（如故障处理）仍可响应 ✓
  - 支持嵌套（内部维护 uxCriticalNesting 计数器）✓
```

嵌套安全性示例：
```
taskENTER_CRITICAL();          // uxCriticalNesting = 1
  delay_us(2);                 // 内部: uxCriticalNesting = 2, 延时, uxCriticalNesting = 1
                               // 仍在临界区 ✓ 不会意外恢复调度
taskEXIT_CRITICAL();           // uxCriticalNesting = 0, 恢复调度
```

DWT->CYCCNT 在临界区期间照常计数（它是硬件自由运行的），精度不受影响。

执行过程示意（delay_us(2)，216MHz）：

```
ticks = 2 * 216 = 432 个周期

DWT->CYCCNT:  ... 10000  10001  10002  ...  10431  10432
                   ↑ start                          ↑ 10432 - 10000 = 432 >= 432, 退出
```

### 3.3 为什么溢出回绕也能正确工作

关键在于无符号整数减法的数学特性：

```
假设 CYCCNT 即将溢出：
  start = 0xFFFFFF00  (接近最大值)
  ticks = 432

  CYCCNT 溢出回绕后：
  DWT->CYCCNT = 0x000001B0  (回绕后的值)

  计算：0x000001B0 - 0xFFFFFF00 = 0x000002B0 (无符号减法)
       = 688 > 432 → 正确退出

  这是因为 uint32_t 减法天然处理了回绕：
  实际经过的周期 = (2^32 - 0xFFFFFF00) + 0x000001B0
                 = 256 + 432 = 688
  与无符号减法结果一致
```

唯一限制：单次延时不能超过 2^32 个周期（约 19.88 秒），否则会"套圈"。

### 3.4 毫秒延时

```c
void delay_ms(uint16_t nms) {
    HAL_Delay(nms);  // 直接使用 HAL_Delay，不关中断
}
```

为什么不用 `delay_us(nms * 1000)`：
- `delay_us` 会关中断，1ms 关中断 = 1 个 tick 周期，严重影响系统实时性
- `HAL_Delay` 基于 SysTick 中断计数（`uwTick++`），不关中断，不阻塞调度
- 职责分离：微秒级精确时序用 `delay_us`（DWT + 关中断），毫秒级等待用 `HAL_Delay`

---

## 4. RTOS 安全性分析

### 当前方案：DWT + taskENTER_CRITICAL (BASEPRI)

```
delay_us(2) 执行流程：

  taskENTER_CRITICAL() → 设置 BASEPRI，屏蔽 RTOS 中断
  ↓                       （高优先级中断仍可响应）
  start = DWT->CYCCNT = 10000
  ticks = 432
  ↓
  忙等 432 个周期（~2us）
  期间不会发生任务切换，但高优先级中断可正常响应
  ↓
  DWT->CYCCNT = 10432, 退出循环
  ↓
  taskEXIT_CRITICAL() → 恢复 BASEPRI

  结果：精确延时 2us ✓
  屏蔽调度时长：~2us（对系统实时性影响可忽略）
```

### 屏蔽调度时长的影响评估

| delay_us 参数 | 屏蔽调度时长 | 对系统的影响 |
|---------------|-------------|-------------|
| 2 us (IIC 时序) | 2 us | 无影响，远小于 FreeRTOS tick 周期 |
| 5 us (LCD 寄存器读) | 5 us | 无影响 |
| 100~120 us (LCD 初始化) | 100~120 us | 轻微影响，但仅在初始化阶段 |

注意：高优先级中断（优先级 < `configMAX_SYSCALL_INTERRUPT_PRIORITY`）在此期间仍可正常响应。

`delay_ms` 已改为 `HAL_Delay`，不关中断，不影响调度。

### 延时函数选型指南

| 场景 | 推荐函数 | 原因 |
|------|---------|------|
| 硬件时序（us 级） | `delay_us()` | DWT + 关中断，精确且不被打断 |
| 外设初始化等待（ms 级） | `delay_ms()` / `HAL_Delay()` | 不关中断，不影响调度 |
| RTOS 任务中等待（ms 级） | `vTaskDelay()` | 让出 CPU，最友好 |

---

## 5. 适用场景与限制

### 适用
- 硬件时序延时（IIC、SPI、LCD 初始化等）
- 中断服务程序中的短延时
- 初始化阶段的等待

### 不适用
- 长时间等待（> 数秒）→ 用 `vTaskDelay()` 或软件定时器
- 需要让出 CPU 的场景 → `delay_us` 是忙等，会阻塞当前任务
- 低功耗模式 → DWT 在 Sleep 模式下可能停止计数

### 精度参数
| 指标 | 值 |
|------|-----|
| 时钟源 | CPU HCLK (216 MHz) |
| 分辨率 | ~4.63 ns |
| 最小延时 | 1 个周期 ≈ 4.63 ns |
| 最大单次延时 | 2^32 / 216M ≈ 19.88 s |
| 误差来源 | 函数调用开销 (~10 cycles ≈ 46ns)，关/开中断指令 (~4 cycles) |
