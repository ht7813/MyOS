// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "stdlib.h"
#include "gdt.h"      // GDT_KERNEL_CODE / DescriptorTablePointer

#define IDT_ENTRIES            256
#define IDT_EXCEPTION_ENTRIES   32   // 0..31 为 CPU 异常

// type_attr = P(1) | DPL(2) | 0 | TYPE(4)，0xE = 64-bit interrupt gate
#define IDT_TYPE_INTERRUPT_GATE  0x8E
#define IDT_TYPE_NOT_PRESENT     0x00

// ============ 16 字节中断门描述符 ============
typedef struct {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;         // bits[2:0] = IST index，其余为 0
    uint8_t  type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed)) IDTEntry;

// ============ idt_stub_common 压栈形成的异常帧（字段顺序 = 低地址 -> 高地址） ============
typedef struct {
    uint64_t rax, rbx, rcx, rdx, rsi, rdi, rbp;
    uint64_t r8, r9, r10, r11, r12, r13, r14, r15;
    uint64_t vector;       // stub 压入
    uint64_t error_code;   // CPU 压入，或 stub 压入的 0
    uint64_t rip, cs, rflags, rsp, ss;  // CPU 压入，iretq 弹出
} __attribute__((packed)) ExceptionFrame;

// idt_stubs.S 中 .quad 形式的 stub 地址表（仅 0..31）
extern uint64_t idt_stub_table[IDT_EXCEPTION_ENTRIES];

// idt_stubs.S: lidt
void idt_load(const DescriptorTablePointer *idtr);

void idt_set_gate(uint8_t vector, uint64_t handler, uint16_t selector, uint8_t type_attr);
void idt_init(void);

// 被 idt_stub_common 调用的 C 异常处理函数（当前策略：打印后停机，不返回）
__attribute__((noreturn))
void idt_exception_handler(const ExceptionFrame *frame);
