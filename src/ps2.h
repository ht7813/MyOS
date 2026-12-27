#pragma once
#include "stdlib.h"

int ps2_init(void);
uint8_t ps2_poll_read(void);
int ps2_poll_has_key(void);
char ps2_scancode_to_ascii(uint8_t scancode);

// IRQ 路径接口（供 irq.c 使用）
void ps2_irq_put_scancode(uint8_t scancode);
void ps2_enable_keyboard_irq(void);
