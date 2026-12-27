// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "stdlib.h"
static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile (
        "inb %1, %0"
        : "=a"(ret)
        : "Nd"(port)
        : "memory"
    );
    return ret;
}

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile (
        "outb %0, %1"
        :
        : "a"(val), "Nd"(port)
        : "memory"
    );
}

// 16位 I/O 操作
static inline uint16_t inw(uint16_t port) {
    uint16_t ret;
    __asm__ volatile (
        "inw %1, %0"
        : "=a"(ret)
        : "Nd"(port)
        : "memory"
    );
    return ret;
}

static inline void outw(uint16_t port, uint16_t val) {
    __asm__ volatile (
        "outw %0, %1"
        :
        : "a"(val), "Nd"(port)
        : "memory"
    );
}

// 32位 I/O 操作
static inline uint32_t inl(uint16_t port) {
    uint32_t ret;
    __asm__ volatile (
        "inl %1, %0"
        : "=a"(ret)
        : "Nd"(port)
        : "memory"
    );
    return ret;
}

static inline void outl(uint16_t port, uint32_t val) {
    __asm__ volatile (
        "outl %0, %1"
        :
        : "a"(val), "Nd"(port)
        : "memory"
    );
}

// 等待 I/O（用于延迟，让硬件完成操作）
static inline void io_wait(void) {
    outb(0x80, 0);
}

// ============ 极简中断开关（保护 printk / 终端输出） ============
// 保存 RFLAGS 后关中断；irq_restore 恢复 IF 等标志（可嵌套、IRQ 上下文安全）
static inline uint64_t irq_save(void) {
    uint64_t flags;
    __asm__ volatile (
        "pushfq\n\t"
        "cli\n\t"
        "popq %0"
        : "=r"(flags)
        :
        : "memory"
    );
    return flags;
}

static inline void irq_restore(uint64_t flags) {
    __asm__ volatile (
        "pushq %0\n\t"
        "popfq"
        :
        : "r"(flags)
        : "memory"
    );
}