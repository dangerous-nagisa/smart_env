/**
 ****************************************************************************************************
 * @file        delay.c
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.0
 * @date        2022-07-19
 * @brief       使用SysTick的普通计数模式对延迟进行管理(支持ucosii)
 *              提供delay_init初始化函数， delay_us和delay_ms等延时函数
 * @license     Copyright (c) 2020-2032, 广州市星翼电子科技有限公司
 ****************************************************************************************************
 * @attention
 *
 * 实验平台:正点原子 阿波罗 F767开发板
 * 在线视频:www.yuanzige.com
 * 技术论坛:www.openedv.com
 * 公司网址:www.alientek.com
 * 购买地址:openedv.taobao.com
 *
 * 修改说明
 * V1.0 20220719
 * 第一次发布
 *
 ****************************************************************************************************
 */

#include "../BSP/sys/sys.h"
#include "../BSP/delay/delay.h"
#include "mydefine.h"

#include "FreeRTOS.h"
#include "task.h"

#define SYS_SUPPORT_OS 1 /* 定义系统支持OS */

static uint32_t g_fac_us = 0; /* us延时倍乘数 (DWT cycles per us) */

/**
 * @brief     初始化延迟函数
 * @param     sysclk: 系统时钟频率, 即CPU频率(rcc_c_ck), 216Mhz
 * @retval    无
 */
void delay_init(uint16_t sysclk) {
#if SYS_SUPPORT_OS
    uint32_t reload;
#endif
    HAL_SYSTICK_CLKSourceConfig(SYSTICK_CLKSOURCE_HCLK);

    g_fac_us = sysclk; /* DWT 每微秒的周期数, 216MHz → 216 */

    /* 初始化 DWT 周期计数器, 用于精确微秒延时 */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;  /* 使能 DWT */
    DWT->CYCCNT = 0;                                   /* 清零计数器 */
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;              /* 启动周期计数 */

#if SYS_SUPPORT_OS
    reload = sysclk;
    reload *= 1000000 / configTICK_RATE_HZ;
    SysTick->CTRL |= SysTick_CTRL_TICKINT_Msk;
    SysTick->LOAD = reload;
    SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
#endif
}


/**
 * @brief     延时nus (基于 DWT 周期计数器, RTOS 安全)
 * @param     nus: 要延时的us数
 * @note      nus取值范围: 0~19884108(最大值即2^32 / g_fac_us @g_fac_us = 216)
 * @retval    无
 */
void delay_us(uint32_t nus) {
    uint32_t ticks = nus * g_fac_us;
    taskENTER_CRITICAL();               /* 屏蔽 RTOS 管理的中断，阻止任务切换 */
    uint32_t start = DWT->CYCCNT;
    while ((DWT->CYCCNT - start) < ticks);
    taskEXIT_CRITICAL();                /* 恢复中断屏蔽 */
}

/**
 * @brief     延时nms
 * @param     nms: 要延时的ms数 (0< nms <= 65535)
 * @note      基于 HAL_Delay, 不关中断, 不影响系统调度
 * @retval    无
 */
void delay_ms(uint16_t nms) {
    HAL_Delay(nms);
}











