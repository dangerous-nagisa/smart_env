# 智能环境监控项目

> 基于 STM32F767IGT6 的嵌入式实时监控系统

**最后更新**: 2026-02-15 23:22:56

---

## 变更记录 (Changelog)

### 2026-02-15 23:22:56
- 初始化项目文档结构
- 完成项目架构扫描与模块识别

---

## 项目愿景

智能环境监控项目是一个基于 STM32F767 高性能 ARM Cortex-M7 微控制器的嵌入式实时系统，集成 FreeRTOS 操作系统，实现环境数据采集、串口通信与实时任务调度。项目采用 DMA + 空闲中断的高效 UART 通信方案，适用于工业监控、物联网数据采集等场景。

---

## 架构总览

### 技术栈
- **MCU**: STM32F767IGT6 (ARM Cortex-M7, 216MHz)
- **RTOS**: FreeRTOS (CMSIS-RTOS v2)
- **HAL**: STM32 HAL Driver
- **构建系统**: CMake + Ninja
- **开发工具**: STM32CubeMX, CLion

### 核心特性
- FreeRTOS 多任务调度
- UART DMA 循环接收 + 空闲中断
- StreamBuffer 流式数据缓冲
- LED 状态指示
- 系统延时与时钟管理

---

## 模块结构图

```mermaid
graph TD
    A["(根) smart_env"] --> B["Core"];
    A --> C["App"];
    A --> D["BSP"];
    A --> E["Drivers"];
    A --> F["Middlewares"];

    B --> B1["Src - 系统初始化"];
    B --> B2["Inc - 头文件"];

    C --> C1["Task_app - 任务管理"];
    C --> C2["uart_app - 串口应用"];

    D --> D1["LED - LED驱动"];
    D --> D2["uart - UART DMA驱动"];
    D --> D3["delay - 延时函数"];
    D --> D4["sys - 系统工具"];

    E --> E1["STM32F7xx_HAL_Driver"];
    E --> E2["CMSIS"];

    F --> F1["FreeRTOS"];

    click C "./App/CLAUDE.md" "查看 App 模块文档"
    click D "./BSP/CLAUDE.md" "查看 BSP 模块文档"
    click B "./Core/CLAUDE.md" "查看 Core 模块文档"
```

---

## 模块索引

| 模块路径 | 职责描述 | 关键文件 |
|---------|---------|---------|
| `Core/` | STM32CubeMX 生成的系统核心代码 | `main.c`, `freertos.c`, `stm32f7xx_it.c` |
| `App/` | 应用层任务与业务逻辑 | `Task_app.c`, `uart_app.c` |
| `BSP/` | 板级支持包（驱动抽象层） | `uart_idle_dma.c`, `led.c`, `delay.c` |
| `Drivers/STM32F7xx_HAL_Driver/` | STM32 HAL 库 | HAL 驱动源码 |
| `Drivers/CMSIS/` | ARM CMSIS 标准接口 | CMSIS Core, DSP, NN |
| `Middlewares/Third_Party/FreeRTOS/` | FreeRTOS 实时操作系统 | 内核源码与移植层 |

---

## 运行与开发

### 构建项目
```bash
# 配置 CMake（Debug 模式）
cmake -B build/Debug -DCMAKE_BUILD_TYPE=Debug -G Ninja

# 编译
cmake --build build/Debug

# 生成的固件
build/Debug/smart_env.elf
build/Debug/smart_env.bin
build/Debug/smart_env.hex
```

### 烧录与调试
- **烧录工具**: STM32CubeProgrammer / OpenOCD / J-Link
- **调试接口**: SWD (PA13/PA14)
- **串口**: USART1 (PA9/PA10, 115200-8-N-1)

### 硬件配置
- **时钟**: HSI 16MHz → PLL → 216MHz
- **缓存**: I-Cache + D-Cache 已启用
- **MPU**: 配置外部存储器保护单元
- **DMA**: DMA2 Stream2 (USART1_RX), DMA2 Stream7 (USART1_TX)

---

## 测试策略

### 单元测试
- 当前项目未集成自动化测试框架
- 建议使用 Unity + CMock 进行 BSP 层单元测试

### 集成测试
- 串口回显测试：发送数据验证 DMA 接收与发送
- 心跳任务测试：观察 1 秒周期的心跳输出
- LED 闪烁测试：验证 GPIO 驱动与任务调度

### 调试工具
- **SWO/ITM**: 实时日志输出
- **SEGGER SystemView**: FreeRTOS 任务可视化
- **串口助手**: UART 通信测试

---

## 编码规范

### 命名约定
- **文件名**: 小写下划线 (`uart_idle_dma.c`)
- **函数名**: 驼峰命名 (`UartDMA_Init`)
- **宏定义**: 大写下划线 (`UART_DMA_RX_BUF_SIZE`)
- **全局变量**: `g_` 前缀 (`g_uart1`)

### 代码风格
- 缩进：4 空格
- 注释：中英文混合，关键逻辑必须注释
- HAL 回调：在 `stm32f7xx_it.c` 或应用层实现

### 用户代码区域
STM32CubeMX 生成的代码使用 `USER CODE BEGIN/END` 标记保护用户代码：
```c
/* USER CODE BEGIN Includes */
#include "mydefine.h"
/* USER CODE END Includes */
```

---

## AI 使用指引

### 项目上下文
- **芯片手册**: STM32F767 Reference Manual (RM0410)
- **HAL 文档**: STM32F7xx HAL Driver User Manual
- **FreeRTOS**: [FreeRTOS.org](https://www.freertos.org/)

### 常见任务
1. **添加新任务**: 在 `App/Task_app.c` 的 `task_init()` 中使用 `xTaskCreate()`
2. **添加外设**: 使用 STM32CubeMX 重新生成代码，保留 `USER CODE` 区域
3. **修改 UART 配置**: 编辑 `BSP/uart/uart_idle_dma.h` 中的宏定义
4. **添加 BSP 驱动**: 在 `BSP/` 下创建新目录，更新 `CMakeLists.txt`

### 关键文件速查
- **系统入口**: `Core/Src/main.c`
- **任务初始化**: `App/Task_app.c`
- **UART 驱动**: `BSP/uart/uart_idle_dma.c`
- **中断处理**: `Core/Src/stm32f7xx_it.c`
- **FreeRTOS 配置**: `Core/Inc/FreeRTOSConfig.h`

### 依赖关系
```
App (应用层)
  ↓ 依赖
BSP (驱动抽象层)
  ↓ 依赖
Core (HAL + CMSIS)
  ↓ 依赖
Drivers (STM32 HAL + CMSIS)
Middlewares (FreeRTOS)
```

---

## 相关资源

- **开发板**: 正点原子 阿波罗 F767
- **技术论坛**: [www.openedv.com](http://www.openedv.com)
- **在线视频**: [www.yuanzige.com](http://www.yuanzige.com)
- **Linker Script**: `STM32F767XX_FLASH.ld`
- **STM32CubeMX 配置**: `smart_env.ioc`
