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