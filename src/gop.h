// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "kernel.h"

int gop_init(KernelBootInfo** info);

void gop_put_pixel(KernelBootInfo* info, unsigned int x, unsigned int y, unsigned int color);
void gop_draw_rect(KernelBootInfo* info, unsigned int x, unsigned int y,
                   unsigned int w, unsigned int h, unsigned int color);
void gop_fill_screen(KernelBootInfo* info, unsigned int color);
void gop_clear(KernelBootInfo* info);
// GOP System No Char Support because of the fucking char never shows.
