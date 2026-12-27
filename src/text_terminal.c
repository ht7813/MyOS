// SPDX-License-Identifier: GPL-2.0-only
#include "text_terminal.h"
#include "gop_text.h"
#include "stdlib.h"
#include "io.h"
#include "alloc.h"

// 静态终端实例（全局）
static TextTerminal g_terminal;

// 初始化终端
TextTerminal* term_init(KernelBootInfo *boot_info) {
    if (!boot_info || !boot_info->fb.base) {
        return NULL;
    }
    
    g_terminal.boot_info = boot_info;
    g_terminal.cols = boot_info->fb.width / TERM_FONT_WIDTH;
    g_terminal.rows = boot_info->fb.height / TERM_FONT_HEIGHT;
    g_terminal.cursor_x = 0;
    g_terminal.cursor_y = 0;
    g_terminal.fg_color = COLOR_WHITE;
    g_terminal.bg_color = COLOR_BLACK;
    g_terminal.cursor_visible = 1;
    g_terminal.cursor_blink_state = 1;
    g_terminal.cursor_last_tick = 0;
    
    // 分配滚动缓冲区
    g_terminal.scroll_buffer_size = 100;  // 保存 100 行历史
    g_terminal.scroll_buffer_head = 0;
    g_terminal.scroll_buffer = (char**)kmalloc(g_terminal.scroll_buffer_size * sizeof(char*));
    for (unsigned int i = 0; i < g_terminal.scroll_buffer_size; i++) {
        g_terminal.scroll_buffer[i] = NULL;
    }
    
    // 清屏
    term_clear(&g_terminal);
    
    return &g_terminal;
}

// 绘制单个字符（直接像素操作）
void term_put_char(TextTerminal *term, unsigned int x, unsigned int y, 
                   char c, unsigned int fg, unsigned int bg) {
    if (!term || !term->boot_info) return;
    
    unsigned int px = x * TERM_FONT_WIDTH;
    unsigned int py = y * TERM_FONT_HEIGHT;
    
    gop_put_char(term->boot_info, px, py, c, fg, bg);
}

// 清屏
void term_clear(TextTerminal *term) {
    if (!term || !term->boot_info) return;
    
    // 用背景色填充整个屏幕
    gop_fill_screen(term->boot_info, term->bg_color);
    
    // 重置光标
    term->cursor_x = 0;
    term->cursor_y = 0;
}

// 滚动屏幕
void term_scroll(TextTerminal *term) {
    if (!term) return;
    
    // 保存当前行到滚动缓冲
    if (term->scroll_buffer) {
        // 分配一行
        char *line = (char*)kmalloc(term->cols + 1);
        if (line) {
            // 读取当前屏幕的第一行（实际上我们无法读取，只能重绘时恢复）
            // 简单方式：只保存行号，不保存内容
            // 这里我们可以存储行内容，但为了简单，先忽略
            line[0] = '\0';
            term->scroll_buffer[term->scroll_buffer_head % term->scroll_buffer_size] = line;
            term->scroll_buffer_head++;
        }
    }
    
    // 向上移动所有行
    //unsigned int row_bytes = term->cols * TERM_FONT_WIDTH * (term->boot_info->fb.bpp / 8);
    unsigned int src_offset = TERM_FONT_HEIGHT * term->boot_info->fb.pitch;
    unsigned int dst_offset = 0;
    //unsigned int total_height = term->rows * TERM_FONT_HEIGHT;
    unsigned int copy_size = (term->rows - 1) * TERM_FONT_HEIGHT * term->boot_info->fb.pitch;
    
    // 使用 memmove 移动帧缓冲内容
    unsigned char *fb = (unsigned char*)(uintptr_t)term->boot_info->fb.base;
    memmove(fb + dst_offset, fb + src_offset, copy_size);
    
    // 清空最后一行
    unsigned int last_line_offset = (term->rows - 1) * TERM_FONT_HEIGHT * term->boot_info->fb.pitch;
    unsigned int last_line_size = TERM_FONT_HEIGHT * term->boot_info->fb.pitch;
    memset(fb + last_line_offset, 0, last_line_size);
}

void term_putchar(TextTerminal *term, char c) {
        if (!term) return;
        term_put_char(term, term->cursor_x, term->cursor_y, ' ',
                          term->fg_color, term->bg_color); // 消除潜在的cursor
        if (c == '\n') {
            term->cursor_x = 0;
            term->cursor_y++;
        } else if (c == '\r') {
            term->cursor_x = 0;
        } else if (c == '\t') {
            term->cursor_x = (term->cursor_x + 4) & ~3;
        } else if (c == '\b') {
            if (term->cursor_x > 0) {
                term->cursor_x--;
            } else if (term->cursor_y > 0) {
                term->cursor_y--;
                term->cursor_x = term->cols - 1;
            }
            // 删除字符
            term_put_char(term, term->cursor_x, term->cursor_y, ' ',
                        term->fg_color, term->bg_color);
        } else {
            // 打印字符
            term_put_char(term, term->cursor_x, term->cursor_y, c, 
                          term->fg_color, term->bg_color);
            term->cursor_x++;
        }
        
        // 检查是否需要换行
        if (term->cursor_x >= term->cols) {
            term->cursor_x = 0;
            term->cursor_y++;
        }
        
        // 检查是否需要滚动
        if (term->cursor_y >= term->rows) {
            term_scroll(term);
            term->cursor_y = term->rows - 1;
        }
}

// 打印字符串
void term_print(TextTerminal *term, const char *str) {
    if (!term || !str) return;

    // 整串原子输出：cursor_x/y 与 framebuffer 不与 IRQ 上下文交错
    uint64_t flags = irq_save();
    while (*str) {
        term_putchar(term, *str);
        str++;
    }

    // 更新光标
    term_update_cursor(term, 0);
    irq_restore(flags);
}

// 带颜色打印
void term_print_color(TextTerminal *term, const char *str, unsigned int fg, unsigned int bg) {
    unsigned int old_fg = term->fg_color;
    unsigned int old_bg = term->bg_color;
    
    term->fg_color = fg;
    term->bg_color = bg;
    term_print(term, str);
    
    term->fg_color = old_fg;
    term->bg_color = old_bg;
}

// 设置光标位置
void term_set_cursor(TextTerminal *term, unsigned int x, unsigned int y) {
    if (!term) return;
    if (x < term->cols) term->cursor_x = x;
    if (y < term->rows) term->cursor_y = y;
    term_update_cursor(term, 0);
}

// 设置光标可见性
void term_set_cursor_visible(TextTerminal *term, int visible) {
    if (!term) return;
    term->cursor_visible = visible;
    if (!visible) {
        // 隐藏光标：用背景色覆盖
        term_put_char(term, term->cursor_x, term->cursor_y, '_', 
                      term->bg_color, term->bg_color);
    }
}

// 更新光标（闪烁）
void term_update_cursor(TextTerminal *term, unsigned long long current_tick) {
    if (!term || !term->cursor_visible) return;
    
    // 如果当前 tick 和上次更新间隔超过闪烁间隔，切换状态
    if (current_tick == 0) {
        // 强制更新
        term_put_char(term, term->cursor_x, term->cursor_y, '_', 
                      term->fg_color, term->bg_color);
        return;
    }
    
    if (current_tick - term->cursor_last_tick > TERM_CURSOR_BLINK_INTERVAL) {
        term->cursor_blink_state = !term->cursor_blink_state;
        term->cursor_last_tick = current_tick;
        
        if (term->cursor_blink_state) {
            term_put_char(term, term->cursor_x, term->cursor_y, '_', 
                          term->fg_color, term->bg_color);
        } else {
            term_put_char(term, term->cursor_x, term->cursor_y, '_', 
                          term->bg_color, term->bg_color);
        }
    }
}

void term_printf(TextTerminal *term, const char *fmt, ...) {
    char buffer[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, 1024, fmt, args);
    va_end(args);
    term_print(term, buffer);
}
