/* SPDX-License-Identifier: GPL-2.0-only */
/* src/gdt_load.S - 由 Makefile 的 $(OUT)%.o: %.S 规则用 $(AS) 直接汇编（无 cpp） */
.section .text
.code64

/* void gdt_load(const DescriptorTablePointer *gdtr);  SysV AMD64: gdtr in %rdi */
.globl gdt_load
.type gdt_load, @function
gdt_load:
    lgdt (%rdi)

    /* 重载所有数据段寄存器为内核数据段 (GDT_KERNEL_DATA = 0x10) */
    movl $0x10, %eax
    movl %eax, %ds
    movl %eax, %es
    movl %eax, %ss
    movl %eax, %fs
    movl %eax, %gs

    /* 用远返回重载 CS 为内核代码段 (GDT_KERNEL_CODE = 0x08)：
       取出返回地址，压入 CS 再压入 RIP，lretq 等效于 ret 且刷新 CS 隐藏描述符缓存 */
    popq %rax
    pushq $0x08
    pushq %rax
    lretq
.size gdt_load, .-gdt_load
