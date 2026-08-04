// SPDX-License-Identifier: GPL-2.0-only
#include "gop.h"
#include "kernel.h"

// ---------- Init ----------
int gop_init(KernelBootInfo** info) {
    return (*info)->fb.base != 0;
}

// ---------- Tool ----------
static inline unsigned int* get_fb(KernelBootInfo* info) {
    return (unsigned int*)info->fb.base;
}

// ---------- Pixel ----------
void gop_put_pixel(KernelBootInfo* info, unsigned int x, unsigned int y, unsigned int color) {
    if (!info->fb.base || x >= info->fb.width || y >= info->fb.height) return;
    unsigned int* fb = get_fb(info);
    fb[y * info->fb.width + x] = color;
}

// ---------- Rect ----------
void gop_draw_rect(KernelBootInfo* info, unsigned int x, unsigned int y,
                   unsigned int w, unsigned int h, unsigned int color) {
    if (!info->fb.base) return;
    if (x >= info->fb.width || y >= info->fb.height) return;
    if (x + w > info->fb.width) w = info->fb.width - x;
    if (y + h > info->fb.height) h = info->fb.height - y;

    unsigned int* fb = get_fb(info);
    for (unsigned int row = 0; row < h; row++) {
        for (unsigned int col = 0; col < w; col++) {
            fb[(y + row) * info->fb.width + (x + col)] = color;
        }
    }
}

// ---------- Fill Screen ----------
void gop_fill_screen(KernelBootInfo* info, unsigned int color) {
    gop_draw_rect(info, 0, 0, info->fb.width, info->fb.height, color);
}

// ---------- Clear ----------
void gop_clear(KernelBootInfo* info) {
    gop_fill_screen(info, 0x00000000);
}
