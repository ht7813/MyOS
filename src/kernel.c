// SPDX-License-Identifier: GPL-2.0-only
#include "gop.h"
void draw_ui(KernelBootInfo* info) {
    // 1. 清屏 - 深蓝色背景
    gop_fill_screen(info, 0x00103060);

    // 2. 顶部状态条 - 深灰色
    gop_draw_rect(info, 0, 0, info->fb.width, 30, 0x00404040);

    // 3. 状态条上的"指示器" - 绿色圆点 (用矩形代替)
    gop_draw_rect(info, 10, 6, 18, 18, 0x00FF00);

    // 4. 主区域边界 - 白色边框
    gop_draw_rect(info, 10, 40, info->fb.width - 20, info->fb.height - 100, 0x00FFFFFF);

    // 5. 一个"进度条" - 蓝色渐变 (多个矩形)
    for (int i = 0; i < 50; i++) {
        unsigned int color = 0x0000FF + (i * 0x000200);  // 从蓝到青渐变
        gop_draw_rect(info, 20 + i * 4, 60, 3, 20, color);
    }

    // 6. 底部按钮模拟 - 两个彩色方块
    gop_draw_rect(info, 100, info->fb.height - 60, 120, 40, 0x00AA00);
    gop_draw_rect(info, 300, info->fb.height - 60, 120, 40, 0x00AA00);

    // 7. 一个"亮灯"效果 - 闪烁色块（静态，先画一个亮色）
    gop_draw_rect(info, info->fb.width - 80, 6, 60, 18, 0x00FF8800);
}
__attribute__((section(".text.entry"))) void _start(void) {
    KernelBootInfo* boot_info;
    boot_info = (KernelBootInfo*)0x5000;
    if (!gop_init(&boot_info)) {
        // 无 GOP，fallback 到串口
        while(1) __asm__("hlt");
    }

    if (boot_info->fb.base) {
        draw_ui(boot_info);
    }

    __asm__("cli");
    while(1) __asm__("hlt");
}
