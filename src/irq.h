// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "stdlib.h"
#include "irq_vectors.h"

#define IRQ0_TIMER_VECTOR      (IRQ_BASE_VECTOR + IRQ_TIMER)
#define IRQ1_KEYBOARD_VECTOR   (IRQ_BASE_VECTOR + IRQ_KEYBOARD)

// PIT/IRQ0 频率：jiffies 每 1/HZ 秒递增一次
#define HZ                     100

// irq_stubs.S 中 .quad 形式的 stub 地址表（32..47 共 16 项）
extern uint64_t irq_stub_table[IRQ_COUNT];

// IRQ handler 在中断上下文调用：ctx 为注册时传入的上下文，不要在其中打印
typedef void (*irq_handler_t)(void *ctx);

// 注册 IDT 向量（IRQ_BASE_VECTOR..IRQ_BASE_VECTOR+IRQ_COUNT-1）的处理函数。
// 不修改 PIC IMR（屏蔽策略仍由 pic_init() 管理）；重复注册返回 -1。
// 成功 0，参数非法或该向量已注册 -1。
int irq_register(uint8_t vector, irq_handler_t handler, void *ctx);

// 8259 PIC 重映射到 32..47、屏蔽除 IRQ0/IRQ1 外的线
void pic_init(void);

// 安装 32..47 中断门、配置 PIT、使能键盘 IRQ（调用时 IF 应为 0）
void irq_init(void);

// 由 irq_stub_common 调用，参数为 IDT 向量号；内部发送正确 EOI
void irq_dispatch(uint64_t vector);

// 全局 jiffies：由 IRQ0 handler 递增，volatile（中断上下文写、主循环读）
extern volatile uint64_t jiffies;

// 供观察/后续调度器使用的计数
uint64_t irq_get_ticks(void);       // 返回 jiffies（IRQ0 tick 计数）
uint64_t irq_get_keyboard_irqs(void);

// 基于 tick 的最小统计与延时（不替换 TSC sleep，不引入调度器）
uint64_t tick_uptime_ms(void);              // 自启动以来的毫秒数，精度 1000/HZ
// 忙等到 jiffies 走过 ms 毫秒（向上取整）；要求 IRQ0 已启用且 IF=1
void tick_sleep_ms(uint64_t ms);
