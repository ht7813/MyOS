#pragma once
#include "stdlib.h"

int ps2_init(void);
uint8_t ps2_poll_read(void);
int ps2_poll_has_key(void);
char ps2_scancode_to_ascii(uint8_t scancode);