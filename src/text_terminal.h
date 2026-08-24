// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "kernel.h"

// 终端颜色（32位 RGB）
#define COLOR_BLACK     0x00000000
#define COLOR_WHITE     0x00FFFFFF
#define COLOR_RED       0x00FF0000
#define COLOR_GREEN     0x0000FF00
#define COLOR_BLUE      0x000000FF
#define COLOR_YELLOW    0x00FFFF00
#define COLOR_CYAN      0x0000FFFF
#define COLOR_MAGENTA   0x00FF00FF
#define COLOR_GRAY      0x00808080

// 终端颜色组合（前景/背景）
#define TERM_WHITE_ON_BLACK   (COLOR_WHITE | (COLOR_BLACK << 32))
#define TERM_GREEN_ON_BLACK   (COLOR_GREEN | (COLOR_BLACK << 32))
#define TERM_RED_ON_BLACK     (COLOR_RED | (COLOR_BLACK << 32))
#define TERM_YELLOW_ON_BLACK  (COLOR_YELLOW | (COLOR_BLACK << 32))

// 终端配置
#define TERM_FONT_WIDTH   8
#define TERM_FONT_HEIGHT  16
#define TERM_CURSOR_BLINK_INTERVAL  500  // 毫秒

// 终端结构
typedef struct {
    KernelBootInfo *boot_info;
    
    // 终端尺寸（字符单位）
    unsigned int cols;
    unsigned int rows;
    
    // 当前光标位置（字符单位）
    unsigned int cursor_x;
    unsigned int cursor_y;
    
    // 颜色
    unsigned int fg_color;
    unsigned int bg_color;
    
    // 光标状态
    int cursor_visible;
    int cursor_blink_state;
    unsigned long long cursor_last_tick;
    
    // 滚动缓冲（保存历史行）
    char **scroll_buffer;
    unsigned int scroll_buffer_size;
    unsigned int scroll_buffer_head;
} TextTerminal;

// 初始化终端
TextTerminal* term_init(KernelBootInfo *boot_info);

void term_putchar(TextTerminal *term, char c);
// 打印字符串（像 printf 一样）
void term_print(TextTerminal *term, const char *str);
void term_print_color(TextTerminal *term, const char *str, unsigned int fg, unsigned int bg);
void term_printf(TextTerminal *term, const char *fmt, ...);

// 清屏
void term_clear(TextTerminal *term);

// 移动光标
void term_set_cursor(TextTerminal *term, unsigned int x, unsigned int y);
void term_set_cursor_visible(TextTerminal *term, int visible);

// 滚动
void term_scroll(TextTerminal *term);

// 更新光标闪烁
void term_update_cursor(TextTerminal *term, unsigned long long current_tick);

// 绘制单个字符（内部使用）
void term_put_char(TextTerminal *term, unsigned int x, unsigned int y, char c, 
                   unsigned int fg, unsigned int bg);