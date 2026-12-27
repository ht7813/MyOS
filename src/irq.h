// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "stdlib.h"
#include "irq_vectors.h"

#define IRQ0_TIMER_VECTOR      (IRQ_BASE_VECTOR + IRQ_TIMER)
#define IRQ1_KEYBOARD_VECTOR   (IRQ_BASE_VECTOR + IRQ_KEYBOARD)

// irq_stubs.S 中 .quad 形式的 stub 地址表（32..47 共 16 项）
extern uint64_t irq_stub_table[IRQ_COUNT];

// 8259 PIC 重映射到 32..47、屏蔽除 IRQ0/IRQ1 外的线
void pic_init(void);

// 安装 32..47 中断门、配置 PIT、使能键盘 IRQ（调用时 IF 应为 0）
void irq_init(void);

// 由 irq_stub_common 调用，参数为 IDT 向量号；内部发送正确 EOI
void irq_dispatch(uint64_t vector);

// 供观察/后续调度器使用的计数
uint64_t irq_get_ticks(void);
uint64_t irq_get_keyboard_irqs(void);
