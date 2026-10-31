// SPDX-License-Identifier: GPL-2.0-only
#include "uart.h"
#include "uart_com1.h"
#include <autoconf.h>

void uart_putc(char c) {
    if (c == '\n') uart_putc('\r');
#ifdef CONFIG_COM1_UART_SUPPORT
    uart_com1_putc(c);
#endif
}

void uart_puts(const char *s) {
    while (*s) {
        uart_putc(*s++);
    }
}
