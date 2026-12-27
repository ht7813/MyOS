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

#define PS2_DATA_PORT      0x60

#define PIC_ICW1_INIT     0x11   // 需要 ICW4 + 初始化
#define PIC_ICW3_MASTER   0x04   // 从片接在 master IRQ2
#define PIC_ICW3_SLAVE    0x02   // 从片级连线号
#define PIC_ICW4_8086     0x01

// 计数（volatile：在中断上下文更新、主循环读取）
// jiffies 为全局符号：IRQ0 每 tick 递增，是 tick 计数的唯一来源
volatile uint64_t jiffies = 0;
static volatile uint64_t irq_keyboard_irqs = 0;

uint64_t irq_get_ticks(void) {
    return jiffies;
}

uint64_t irq_get_keyboard_irqs(void) {
    return irq_keyboard_irqs;
}

// ============ 基于 tick 的最小统计与延时 ============
uint64_t tick_uptime_ms(void) {
    return (jiffies * 1000) / HZ;
}

void tick_sleep_ms(uint64_t ms) {
    // ms * HZ / 1000 向上取整，保证不短于请求的毫秒数
    uint64_t ticks = (ms * HZ + 999) / 1000;
    if (ticks == 0) {
        return;
    }
    uint64_t start = jiffies;
    while (jiffies - start < ticks) {
        __asm__ volatile ("pause");
    }
}

// ============ 通用 IRQ 注册表（索引为 IRQ 线号 = vector - IRQ_BASE_VECTOR） ============
static irq_handler_t irq_handlers[IRQ_COUNT];
static void *irq_handler_ctx[IRQ_COUNT];

int irq_register(uint8_t vector, irq_handler_t handler, void *ctx) {
    if (vector < IRQ_BASE_VECTOR || vector >= IRQ_BASE_VECTOR + IRQ_COUNT) {
        return -1;
    }
    if (handler == NULL) {
        return -1;
    }
    uint8_t irq = (uint8_t)(vector - IRQ_BASE_VECTOR);
    if (irq_handlers[irq] != NULL) {
        return -1;   // 不覆盖已有注册
    }
    irq_handlers[irq] = handler;
    irq_handler_ctx[irq] = ctx;
    return 0;
}

// ============ 内置 handler（行为与原先 switch 分支一致） ============
static void irq_timer_handler(void *ctx) {
    // IRQ 上下文不打印，只累计计数（用 irq_get_ticks() 查询）：
    // printk/终端输出与 shell 主循环共用 cursor/framebuffer，不能在中断里交错输出
    volatile uint64_t *ticks = (volatile uint64_t *)ctx;
    (*ticks)++;
}

static void irq_keyboard_handler(void *ctx) {
    volatile uint64_t *count = (volatile uint64_t *)ctx;
    uint8_t scancode = inb(PS2_DATA_PORT);
    (*count)++;
#ifdef CONFIG_PS2_KEYBOARD
    ps2_irq_put_scancode(scancode);
#else
    (void)scancode;
#endif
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
    uint16_t divisor = (uint16_t)(PIT_FREQ / HZ);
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

    // 注册内置 handler，保留原 IRQ0(timer)/IRQ1(keyboard) 行为；
    // ctx 直接复用现有计数变量，不新增状态
    (void)irq_register((uint8_t)IRQ0_TIMER_VECTOR, irq_timer_handler,
                       (void *)&jiffies);
    (void)irq_register((uint8_t)IRQ1_KEYBOARD_VECTOR, irq_keyboard_handler,
                       (void *)&irq_keyboard_irqs);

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

    // IRQ7/IRQ15 伪中断：不发送 EOI；其它线已被屏蔽
    if (irq == 7 || irq == 15) return;

    irq_handler_t handler = irq_handlers[irq];
    if (handler != NULL) {
        handler(irq_handler_ctx[irq]);
    }

    pic_send_eoi(irq);
}
