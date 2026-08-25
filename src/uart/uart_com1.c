// SPDX-License-Identifier: GPL-2.0-only
// UART Legacy COM1 (qemu serial) Implementation
#include "uart_com1.h"
#include "../io.h"

void uart_com1_putc(char c) {
    // Why there is a asm volatile?
    /*__asm__ volatile (
        "mov $0x3F8, %%dx\n"
        "mov %0, %%al\n"
        "out %%al, %%dx\n"
        :
        : "r"(c)
        : "rdx", "rax"
    );*/
    outb(0x3F8, c);
}
