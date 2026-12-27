/* SPDX-License-Identifier: GPL-2.0-only */
/* src/idt_stubs.S - 由 Makefile 的 $(OUT)%.o: %.S 规则用 $(AS) 直接汇编（无 cpp） */
.section .text
.code64

.extern idt_exception_handler

/* ------------------------------------------------------------------
   异常 stub：
   CPU 已压入 SS/RSP/RFLAGS/CS/RIP，部分向量还额外压入 error_code。
   为了统一入口，无错误码的向量由 stub 压入一个 0，然后两边都压入向量号。
   ------------------------------------------------------------------ */
.macro STUB_NOERR vec
.globl isr_stub_\vec
.type isr_stub_\vec, @function
isr_stub_\vec:
    pushq $0
    pushq $\vec
    jmp idt_stub_common
.size isr_stub_\vec, .-isr_stub_\vec
.endm

.macro STUB_ERR vec
.globl isr_stub_\vec
.type isr_stub_\vec, @function
isr_stub_\vec:
    pushq $\vec           /* error_code 已由 CPU 压在向量号之上 */
    jmp idt_stub_common
.size isr_stub_\vec, .-isr_stub_\vec
.endm

/* 不压错误码：0..7, 9, 15, 16, 18..20, 22..28, 31 */
.irp V, 0,1,2,3,4,5,6,7,9,15,16,18,19,20,22,23,24,25,26,27,28,31
STUB_NOERR \V
.endr

/* 压错误码（Intel SDM / OSDev）：8,10,11,12,13,14,17,21,29,30 */
.irp V, 8,10,11,12,13,14,17,21,29,30
STUB_ERR \V
.endr

/* ------------------------------------------------------------------
   统一入口：按 ExceptionFrame 的顺序保存 15 个通用寄存器，
   然后以 %rsp 为参数调用 C handler。
   ------------------------------------------------------------------ */
.globl idt_stub_common
.type idt_stub_common, @function
idt_stub_common:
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

    movq %rsp, %rdi          /* ExceptionFrame *frame */
    movq %rsp, %rbp           /* 备份帧地址 */
    andq $-16, %rsp           /* SysV ABI: call 前 16 字节对齐 */
    call idt_exception_handler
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
    addq $16, %rsp            /* 丢弃 vector 与 error_code */
    iretq
.size idt_stub_common, .-idt_stub_common

/* void idt_load(const DescriptorTablePointer *idtr);  SysV AMD64: idtr in %rdi */
.globl idt_load
.type idt_load, @function
idt_load:
    lidt (%rdi)
    ret
.size idt_load, .-idt_load

/* ------------------------------------------------------------------
   stub 地址表（0..31），由 C 侧读取填充 IDT
   ------------------------------------------------------------------ */
.section .rodata
.balign 8
.globl idt_stub_table
.type idt_stub_table, @object
idt_stub_table:
.irp V, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    .quad isr_stub_\V
.endr
.size idt_stub_table, .-idt_stub_table
