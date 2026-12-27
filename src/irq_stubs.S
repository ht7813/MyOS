/* SPDX-License-Identifier: GPL-2.0-only */
/* src/irq_stubs.S - 由 Makefile 的 $(OUT)%.o: %.S 规则经 $(CC) 预处理后用 GAS 汇编 */
#include "irq_vectors.h"

.section .text
.code64

.extern irq_dispatch

/* ------------------------------------------------------------------
   IRQ stub：CPU 压入 SS/RSP/RFLAGS/CS/RIP，不压 error_code。
   与异常侧保持同样的帧形状：补一个 dummy error_code，再压向量号。
   ------------------------------------------------------------------ */
.macro IRQ_STUB vec
.globl irq_stub_\vec
.type irq_stub_\vec, @function
irq_stub_\vec:
    pushq $0
    pushq $\vec
    jmp irq_stub_common
.size irq_stub_\vec, .-irq_stub_\vec
.endm

/* IRQ_BASE_VECTOR..IRQ_BASE_VECTOR+IRQ_COUNT-1 (32..47) */
.irp V, IRQ_VECTOR_LIST
IRQ_STUB \V
.endr

/* ------------------------------------------------------------------
   统一 IRQ 入口：寄存器保存顺序与 idt_stub_common 完全一致，
   因此栈帧仍符合 ExceptionFrame；这里只把 vector 作为整数传给 C。
   15 个 GPR = 15*8 = 120 字节，故 vector 位于 120(%rsp)。
   ------------------------------------------------------------------ */
.globl irq_stub_common
.type irq_stub_common, @function
irq_stub_common:
    pushq %r15
    pushq %r14
    pushq %r13
    pushq %r12
    pushq %r11
    pushq %r10
    pushq %r9
    pushq %r8
    pushq %rbp
    pushq %rdi
    pushq %rsi
    pushq %rdx
    pushq %rcx
    pushq %rbx
    pushq %rax

    movq 120(%rsp), %rdi      /* vector -> irq_dispatch(uint64_t vector) */
    movq %rsp, %rbp           /* 备份帧地址 */
    andq $-16, %rsp           /* SysV ABI: call 前 16 字节对齐 */
    call irq_dispatch
    movq %rbp, %rsp

    popq %rax
    popq %rbx
    popq %rcx
    popq %rdx
    popq %rsi
    popq %rdi
    popq %rbp
    popq %r8
    popq %r9
    popq %r10
    popq %r11
    popq %r12
    popq %r13
    popq %r14
    popq %r15
    addq $16, %rsp            /* 丢弃 vector 与 dummy error_code */
    iretq
.size irq_stub_common, .-irq_stub_common

/* ------------------------------------------------------------------
   stub 地址表（16 项），由 irq_init() 读取填充 IDT 32..47
   ------------------------------------------------------------------ */
.section .rodata
.balign 8
.globl irq_stub_table
.type irq_stub_table, @object
irq_stub_table:
.irp V, IRQ_VECTOR_LIST
    .quad irq_stub_\V
.endr
.size irq_stub_table, .-irq_stub_table
