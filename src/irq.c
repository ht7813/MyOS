// SPDX-License-Identifier: GPL-2.0-only
#include "irq.h"
#include "idt.h"
#include "gdt.h"
#include "io.h"
#include "printk.h"
#include "ps2.h"
#include <autoconf.h>

// ============ 8259 PIC / PIT 端口 ============
#define PIC_MASTER_CMD    0x20
#define PIC_MASTER_DATA   0x21
#define PIC_SLAVE_CMD     0xA0
#define PIC_SLAVE_DATA    0xA1
#define PIC_EOI           0x20

#define PIT_CHANNEL0      0x40
#define PIT_CMD           0x43
#define PIT_FREQ          1193182
#define PIT_HZ            100

#define PS2_DATA_PORT      0x60

#define PIC_ICW1_INIT     0x11   // 需要 ICW4 + 初始化
#define PIC_ICW3_MASTER   0x04   // 从片接在 master IRQ2
#define PIC_ICW3_SLAVE    0x02   // 从片级连线号
#define PIC_ICW4_8086     0x01

// 计数（volatile：在中断上下文更新、主循环读取）
static volatile uint64_t irq_ticks = 0;
static volatile uint64_t irq_keyboard_irqs = 0;

uint64_t irq_get_ticks(void) {
    return irq_ticks;
}

uint64_t irq_get_keyboard_irqs(void) {
    return irq_keyboard_irqs;
}

// IRQ0/IRQ1 之外的线全部屏蔽：master 0b11111100，slave 全 1
void pic_init(void) {
    outb(PIC_MASTER_CMD, PIC_ICW1_INIT);    io_wait();
    outb(PIC_SLAVE_CMD,  PIC_ICW1_INIT);    io_wait();
    outb(PIC_MASTER_DATA, (uint8_t)IRQ_BASE_VECTOR);        io_wait();
    outb(PIC_SLAVE_DATA,  (uint8_t)(IRQ_BASE_VECTOR + 8));  io_wait();
    outb(PIC_MASTER_DATA, PIC_ICW3_MASTER);  io_wait();
    outb(PIC_SLAVE_DATA, PIC_ICW3_SLAVE);    io_wait();
    outb(PIC_MASTER_DATA, PIC_ICW4_8086);    io_wait();
    outb(PIC_SLAVE_DATA,  PIC_ICW4_8086);    io_wait();

    outb(PIC_MASTER_DATA, 0xFC);
    outb(PIC_SLAVE_DATA,  0xFF);
    io_wait();
}

// IRQ >= 8 来自从片：先给从片 EOI，再给主片 EOI
static void pic_send_eoi(uint8_t irq) {
    if (irq >= 8) {
        outb(PIC_SLAVE_CMD, PIC_EOI);
    }
    outb(PIC_MASTER_CMD, PIC_EOI);
}

// 让 IRQ0 以固定频率触发（cpu_freq_init() 已完成校准，sleep() 用 TSC 不受影响）
static void pit_init(void) {
    uint16_t divisor = (uint16_t)(PIT_FREQ / PIT_HZ);
    outb(PIT_CMD, 0x36);   // 通道 0、先低后高、模式 3(方波)、二进制
    outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CHANNEL0, (uint8_t)(divisor >> 8));
}

void irq_init(void) {
    // IDT 已在 idt_init() 中 lidt，这里就地填门即可（base/limit 不变）
    for (unsigned int i = 0; i < IRQ_COUNT; i++) {
        idt_set_gate((uint8_t)(IRQ_BASE_VECTOR + i), irq_stub_table[i],
                     GDT_KERNEL_CODE, IDT_TYPE_INTERRUPT_GATE);
    }

    pic_init();
    pit_init();
#ifdef CONFIG_PS2_KEYBOARD
    ps2_enable_keyboard_irq();
#endif

    printk("IRQ: PIC remapped to %u-%u, IRQ0(timer)/IRQ1(keyboard) enabled\n",
           IRQ_BASE_VECTOR, IRQ_BASE_VECTOR + IRQ_COUNT - 1);
}

void irq_dispatch(uint64_t vector) {
    if (vector < IRQ_BASE_VECTOR || vector >= IRQ_BASE_VECTOR + IRQ_COUNT) {
        return;
    }
    uint8_t irq = (uint8_t)(vector - IRQ_BASE_VECTOR);

    switch (irq) {
    case IRQ_TIMER:
        irq_ticks++;
        // 每秒打印一次，便于观察 tick 与键盘中断计数
        if ((irq_ticks % PIT_HZ) == 0) {
            printk_level(LOGLEVEL_DEBUG, "IRQ0 tick=%lu kbd_irq=%lu\n",
                         (unsigned long)irq_ticks,
                         (unsigned long)irq_keyboard_irqs);
        }
        break;
    case IRQ_KEYBOARD: {
        uint8_t scancode = inb(PS2_DATA_PORT);
        irq_keyboard_irqs++;
#ifdef CONFIG_PS2_KEYBOARD
        ps2_irq_put_scancode(scancode);
#endif
        break;
    }
    default:
        // IRQ7/IRQ15 伪中断：不发送 EOI；其它线已被屏蔽
        if (irq == 7 || irq == 15) return;
        break;
    }

    pic_send_eoi(irq);
}
