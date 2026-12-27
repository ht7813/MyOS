// SPDX-License-Identifier: GPL-2.0-only
#pragma once
// 仅供 #define 的 IRQ 常量：C 侧 (irq.c/irq.h) 与预处理后的 .S (irq_stubs.S) 共享。
// 本文件不要放任何 C 声明或类型定义，否则 .S 无法汇编。
#define IRQ_BASE_VECTOR   32
#define IRQ_COUNT         16
#define IRQ_TIMER         0
#define IRQ_KEYBOARD      1

// 供 .S 的 .irp 使用（cpp 会把宏展开成向量列表）
#define IRQ_VECTOR_LIST  32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47
