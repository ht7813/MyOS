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

// ============ 现场转储（通用异常与 #PF 共用），顺序与 ExceptionFrame 一致 ============
static void print_registers(const ExceptionFrame *frame) {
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
}

// ============ 停机（不调用 panic，避免 CONFIG_DEBUG_KERNEL 下 int3 递归异常） ============
__attribute__((noreturn))
static void halt_cpu(const char *msg) {
    printk("%s\n", msg);
    __asm__ volatile ("cli");
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

// ============ #PF(14) 专门入口：默认只诊断并停机，可在未来替换为可恢复实现 ============
void page_fault_handler(ExceptionFrame *frame) {
    uint64_t cr2 = read_cr2();
    uint64_t err = frame->error_code;

    printk("\n========== PAGE FAULT (#PF) ==========\n");
    printk("CR2=0x%lx error_code=0x%lx\n",
           (unsigned long)cr2, (unsigned long)err);
    printk("PF flags: P=%lu W=%lu U=%lu R=%lu I=%lu\n",
           (unsigned long)(err & 1), (unsigned long)((err >> 1) & 1),
           (unsigned long)((err >> 2) & 1), (unsigned long)((err >> 3) & 1),
           (unsigned long)((err >> 4) & 1));
    print_registers(frame);
    printk("======================================\n");
    halt_cpu("No page fault handler installed, system halted.");
}

// ============ 统一异常入口（可返回；返回后由 idt_stub_common 完成 iretq） ============
void idt_exception_handler(ExceptionFrame *frame) {
    if (frame->vector == IDT_VECTOR_PAGE_FAULT) {
        page_fault_handler(frame);
        // 未来 page_fault_handler 修复映射后返回时，这里直接返回即可
        return;
    }

    const char *name = (frame->vector < IDT_EXCEPTION_ENTRIES)
                       ? exception_names[frame->vector] : "Unknown";

    printk("\n========== CPU EXCEPTION ==========\n");
    printk("Exception %lu (%s), error_code=0x%lx\n",
           (unsigned long)frame->vector, name, (unsigned long)frame->error_code);
    print_registers(frame);
    printk("==================================\n");
    halt_cpu("Unhandled exception, system halted.");
}
