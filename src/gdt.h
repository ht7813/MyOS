// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "stdlib.h"

// ============ GDT 选择器（索引 << 3） ============
#define GDT_NULL_SELECTOR   0x00
#define GDT_KERNEL_CODE     0x08
#define GDT_KERNEL_DATA     0x10
#define GDT_USER_DATA       0x18
#define GDT_USER_CODE       0x20
#define GDT_TSS             0x28

// 用户态还需带 RPL=3
#define GDT_USER_DATA_RPL3  (GDT_USER_DATA | 3)
#define GDT_USER_CODE_RPL3  (GDT_USER_CODE | 3)

#define GDT_ENTRIES         7   // 含 TSS 的 16 字节系统描述符（占两项）

// ============ 8 字节段描述符（long mode 下 base/limit 对代码/数据段无效） ============
typedef struct {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;            // P | DPL | S | TYPE
    uint8_t  flags_limit_high;  // G | D/B | L | AVL | limit[19:16]
    uint8_t  base_high;
} __attribute__((packed)) GDTEntry;

// ============ GDTR / IDTR 共用格式：16 位 limit + 64 位 base ============
typedef struct {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed)) DescriptorTablePointer;

// gdt_load.S: lgdt + 段寄存器重载 + 远返回重载 CS
void gdt_load(const DescriptorTablePointer *gdtr);
void gdt_init(void);
