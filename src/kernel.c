// SPDX-License-Identifier: GPL-2.0-only
#include "stdlib.h"
#include "gop.h"
#include "gop_text.h"
#include "text_terminal.h"
#include <autoconf.h>
#include "printk.h"
#include "panic.h"
#include "cpu_freq.h"
void kernel_main(KernelBootInfo* boot_info);
void draw_ui(KernelBootInfo* info);
void _start(KernelBootInfo* boot_info) {
    kernel_main(boot_info); // Start Kernel
    __asm__("int3"); // Shouldn't go here
}
static TextTerminal* term;
void kernel_main(KernelBootInfo* boot_info) {
    cpu_freq_init();
    printk_init();
#if CONFIG_GOP_SUPPORT
    if (gop_init(&boot_info)) {
#if CONFIG_TEXT_TERM_SUPPORT
        term = term_init(boot_info);
        printk_init_textterm(term);
#endif
    }
#endif
    printk_set_level(LOGLEVEL_DEBUG); 
    char cmdline_ascii[256];
    char vendor_ascii[256];
    
    // Convert UEFI wide strings to ASCII for printk
    uefi_wstr_to_ascii((const unsigned short*)boot_info->cmdline, cmdline_ascii, sizeof(cmdline_ascii));
    uefi_wstr_to_ascii((const unsigned short*)boot_info->firmware_vendor, vendor_ascii, sizeof(vendor_ascii));
    printk_level(LOGLEVEL_INFO, "Starting MyOS Kernel 0.1 with cmdline: %s\n", cmdline_ascii);
    printk_level(LOGLEVEL_INFO, "Firmware Vendor: %s\n", vendor_ascii);
#if CONFIG_TEXT_TERM_SUPPORT
    term_print_color(term, "========================================\n", 
                     COLOR_CYAN, COLOR_BLACK);
    term_print_color(term, "        MyOS Kernel v0.1\n", 
                     COLOR_YELLOW, COLOR_BLACK);
    term_print_color(term, "========================================\n\n", 
                     COLOR_CYAN, COLOR_BLACK);
    
    term_print(term, "Hello, MyOS!\n");
    term_print(term, "GOP Text Rendering System works!\n");
    term_print_color(term, "Font rendering test\n", COLOR_GREEN, COLOR_BLACK);
    
    term_printf(term, "Screen: %dx%d characters\n", term->cols, term->rows);
    term_printf(term, "Resolution: %dx%d pixels\n", 
                boot_info->fb.width, boot_info->fb.height);
    
    // 多行测试
    for (int i = 0; i < 30; i++) {
        term_printf(term, "Line %d: This is a test line.\n", i);
    }
#endif
    printk_level(LOGLEVEL_DEBUG, "Your cpu freq: %lu", get_cpu_freq());

    __asm__("cli");
    unsigned long long tick = 0;
    int count = 0;
    #if CONFIG_TEXT_TERM_SUPPORT
    while (count <= 15) {
        tick += 10;
        term_update_cursor(term, tick);
        if (tick % 2000 == 0) printk_level(LOGLEVEL_DEBUG, "Count: %d", count++);
        
        // 简单的延迟
        for (volatile int i = 0; i < 1000000; i++);
    }
    #endif
    #if CONFIG_GOP_SUPPORT
    draw_ui(boot_info);
    #endif
    while(1) __asm__("hlt");
}
#if CONFIG_GOP_SUPPORT
// Placeholder
void draw_ui(KernelBootInfo* info) {
    if (info->fb.base == (unsigned long long)NULL) panic("GOP not initialized! Cannot continue!");
    gop_fill_screen(info, 0x00103060);

    gop_draw_rect(info, 0, 0, info->fb.width, 30, 0x00404040);

    gop_draw_rect(info, 10, 6, 18, 18, 0x00FF00);

    gop_draw_rect(info, 10, 40, info->fb.width - 20, info->fb.height - 100, 0x00FFFFFF);

    for (int i = 0; i < 50; i++) {
        unsigned int color = 0x0000FF + (i * 0x000200);
        gop_draw_rect(info, 20 + i * 4, 60, 3, 20, color);
    }

    gop_draw_rect(info, 100, info->fb.height - 60, 120, 40, 0x00AA00);
    gop_draw_rect(info, 300, info->fb.height - 60, 120, 40, 0x00AA00);

    gop_draw_rect(info, info->fb.width - 80, 6, 60, 18, 0x00FF8800);
}
#endif
