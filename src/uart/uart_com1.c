// SPDX-License-Identifier: GPL-2.0-only
// UART Legacy COM1 (qemu serial) Implementation
#include "uart.h"

void uart_putc(char c) {
    // Why there is a asm volatile?
    __asm__ volatile (
        "mov $0x3F8, %%dx\n"
        "mov %0, %%al\n"
        "out %%al, %%dx\n"
        :
        : "r"(c)
        : "rdx", "rax"
    );
}

void uart_puts(const char *s) {
    while (*s) {
        uart_putc(*s++);
    }
}
