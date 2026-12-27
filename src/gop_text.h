// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "gop.h"
void gop_put_char(KernelBootInfo *info, unsigned int x, unsigned int y, char c,
                  unsigned int fg_color, unsigned int bg_color);
void gop_print(KernelBootInfo *info, unsigned int x, unsigned int y, const char *str,
               unsigned int fg_color, unsigned int bg_color);
