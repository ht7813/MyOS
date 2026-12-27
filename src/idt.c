// SPDX-License-Identifier: GPL-2.0-only
#include "idt.h"
#include "printk.h"

static IDTEntry idt[IDT_ENTRIES] __attribute__((aligned(8)));
static DescriptorTablePointer idtr;

static const char *exception_names[IDT_EXCEPTION_ENTRIES] = {
    "Divide Error",                     // 0  #DE
    "Debug",                           // 1  #DB
    "Non-Maskable Interrupt",          // 2  NMI
    "Breakpoint",                      // 3  #BP
    "Overflow",                        // 4  #OF
    "Bound Range Exceeded",             // 5  #BR
    "Invalid Opcode",                   // 6  #UD
    "Device Not Available",             // 7  #NM
    "Double Fault",                    // 8  #DF
    "Coprocessor Segment Overrun",      // 9
    "Invalid TSS",                      // 10 #TS
    "Segment Not Present",              // 11 #NP
    "Stack-Segment Fault",              // 12 #SS
    "General Protection Fault",         // 13 #GP
    "Page Fault",                       // 14 #PF
    "Reserved",                        // 15
    "x87 Floating-Point Exception",     // 16 #MF
    "Alignment Check",                  // 17 #AC
    "Machine Check",                    // 18 #MC
    "SIMD Floating-Point Exception",    // 19 #XM
    "Virtualization Exception",         // 20 #VE
    "Control Protection Exception",     // 21 #CP
    "Reserved",                        // 22
    "Reserved",                        // 23
    "Reserved",                        // 24
    "Reserved",                        // 25
    "Reserved",                        // 26
    "Reserved",                        // 27
    "Hypervisor Injection Exception",   // 28 #HV
    "VMM Communication Exception",      // 29 #VC
    "Security Exception",               // 30 #SX
    "Reserved"                         // 31
};

void idt_set_gate(uint8_t vector, uint64_t handler, uint16_t selector, uint8_t type_attr) {
    IDTEntry *entry = &idt[vector];
    entry->offset_low   = (uint16_t)(handler & 0xFFFF);
    entry->selector     = selector;
    entry->ist          = 0;
    entry->type_attr    = type_attr;
    entry->offset_mid   = (uint16_t)((handler >> 16) & 0xFFFF);
    entry->offset_high  = (uint32_t)((handler >> 32) & 0xFFFFFFFF);
    entry->reserved     = 0;
}

void idt_init(void) {
    // 256 项先全部清成 not-present，32..255 留给后续 IRQ/PIC/APIC 注册
    memset_zero(idt, sizeof(idt));
    memset_zero(&idtr, sizeof(idtr));

    for (unsigned int i = 0; i < IDT_EXCEPTION_ENTRIES; i++) {
        idt_set_gate((uint8_t)i, idt_stub_table[i],
                     GDT_KERNEL_CODE, IDT_TYPE_INTERRUPT_GATE);
    }

    idtr.limit = (uint16_t)(sizeof(idt) - 1);
    idtr.base = (uint64_t)(uintptr_t)idt;

    idt_load(&idtr);
    printk("IDT: 256 entries, exception stubs 0-31 installed\n");
}

__attribute__((noreturn))
void idt_exception_handler(const ExceptionFrame *frame) {
    const char *name = (frame->vector < IDT_EXCEPTION_ENTRIES)
                       ? exception_names[frame->vector] : "Unknown";

    printk("\n========== CPU EXCEPTION ==========\n");
    printk("Exception %lu (%s), error_code=0x%lx\n",
           (unsigned long)frame->vector, name, (unsigned long)frame->error_code);
    printk("RIP=0x%lx CS=0x%lx RFLAGS=0x%lx\n",
           (unsigned long)frame->rip, (unsigned long)frame->cs,
           (unsigned long)frame->rflags);
    printk("RSP=0x%lx SS=0x%lx\n",
           (unsigned long)frame->rsp, (unsigned long)frame->ss);
    printk("RAX=0x%lx RBX=0x%lx RCX=0x%lx RDX=0x%lx\n",
           (unsigned long)frame->rax, (unsigned long)frame->rbx,
           (unsigned long)frame->rcx, (unsigned long)frame->rdx);
    printk("RSI=0x%lx RDI=0x%lx RBP=0x%lx\n",
           (unsigned long)frame->rsi, (unsigned long)frame->rdi,
           (unsigned long)frame->rbp);
    printk("R8=0x%lx R9=0x%lx R10=0x%lx R11=0x%lx\n",
           (unsigned long)frame->r8, (unsigned long)frame->r9,
           (unsigned long)frame->r10, (unsigned long)frame->r11);
    printk("R12=0x%lx R13=0x%lx R14=0x%lx R15=0x%lx\n",
           (unsigned long)frame->r12, (unsigned long)frame->r13,
           (unsigned long)frame->r14, (unsigned long)frame->r15);
    printk("==================================\n");
    printk("Unhandled exception, system halted.\n");

    // 不调用 panic()：CONFIG_DEBUG_KERNEL 下 panic() 会执行 int3 再次触发异常
    __asm__ volatile ("cli");
    for (;;) {
        __asm__ volatile ("hlt");
    }
}
