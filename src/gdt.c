// SPDX-License-Identifier: GPL-2.0-only
#include "gdt.h"
#include "printk.h"

// ============ 描述符索引 ============
#define GDT_IDX_NULL          0
#define GDT_IDX_KERNEL_CODE   1
#define GDT_IDX_KERNEL_DATA   2
#define GDT_IDX_USER_DATA     3
#define GDT_IDX_USER_CODE     4
#define GDT_IDX_TSS           5   // 64 位 TSS 系统描述符占 5、6 两项

// ============ access = P(1) | DPL(2) | S(1) | TYPE(4) ============
#define GDT_ACCESS_KERNEL_CODE  0x9A  // P=1 DPL=0 S=1 代码/可读
#define GDT_ACCESS_KERNEL_DATA  0x92  // P=1 DPL=0 S=1 数据/可写
#define GDT_ACCESS_USER_CODE   0xFA  // DPL=3
#define GDT_ACCESS_USER_DATA   0xF2  // DPL=3
#define GDT_ACCESS_TSS_NOT_PRESENT 0x09  // S=0 TYPE=9(64-bit TSS available), P=0

// ============ flags 高半字节 = G(1) | D/B(1) | L(1) | AVL(1) ============
#define GDT_FLAGS_LONG_CODE  0x0A  // G=1, L=1
#define GDT_FLAGS_DATA       0x00
#define GDT_FLAGS_TSS        0x00

#define GDT_FLAT_LIMIT  0xFFFFF

static GDTEntry gdt[GDT_ENTRIES] __attribute__((aligned(8)));
static DescriptorTablePointer gdtr;

static void gdt_encode(GDTEntry *entry, uint32_t base, uint32_t limit,
                       uint8_t access, uint8_t flags) {
    entry->limit_low        = (uint16_t)(limit & 0xFFFF);
    entry->base_low         = (uint16_t)(base & 0xFFFF);
    entry->base_mid         = (uint8_t)((base >> 16) & 0xFF);
    entry->access           = access;
    entry->flags_limit_high = (uint8_t)(((limit >> 16) & 0x0F) | ((flags & 0x0F) << 4));
    entry->base_high        = (uint8_t)((base >> 24) & 0xFF);
}

void gdt_init(void) {
    memset_zero(gdt, sizeof(gdt));
    memset_zero(&gdtr, sizeof(gdtr));

    // 0: null 描述符（保持全 0）
    // 1/2: 内核 64 位代码段 / 数据段，平坦模型（long mode 忽略 base/limit）
    gdt_encode(&gdt[GDT_IDX_KERNEL_CODE], 0, GDT_FLAT_LIMIT,
               GDT_ACCESS_KERNEL_CODE, GDT_FLAGS_LONG_CODE);
    gdt_encode(&gdt[GDT_IDX_KERNEL_DATA], 0, GDT_FLAT_LIMIT,
               GDT_ACCESS_KERNEL_DATA, GDT_FLAGS_DATA);
    // 3/4: 用户数据段 / 用户 64 位代码段（尚未进入用户态）
    gdt_encode(&gdt[GDT_IDX_USER_DATA], 0, GDT_FLAT_LIMIT,
               GDT_ACCESS_USER_DATA, GDT_FLAGS_DATA);
    gdt_encode(&gdt[GDT_IDX_USER_CODE], 0, GDT_FLAT_LIMIT,
               GDT_ACCESS_USER_CODE, GDT_FLAGS_LONG_CODE);
    // 5/6: TSS 预留。系统描述符类型为 64-bit TSS available、P=0；
    //      真正启用时需要写入 64 位 base / 32 位 limit 并执行 ltr。
    gdt_encode(&gdt[GDT_IDX_TSS], 0, 0,
               GDT_ACCESS_TSS_NOT_PRESENT, GDT_FLAGS_TSS);

    gdtr.limit = (uint16_t)(sizeof(gdt) - 1);
    gdtr.base = (uint64_t)(uintptr_t)gdt;

    gdt_load(&gdtr);
    printk("GDT: 7 entries loaded (kernel/user segments, TSS reserved)\n");
}
