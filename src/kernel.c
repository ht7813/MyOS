// SPDX-License-Identifier: GPL-2.0-only
#ifndef __KERNEL__
#error This is Kernel Source, DO NOT Compile Directly, Use make instead
#endif

#include "stdlib.h"
#include "gop.h"
#include "gop_text.h"
#include "text_terminal.h"
#include <autoconf.h>
#include "printk.h"
#include "panic.h"
#include "vm_detect.h"
#include "cpu_freq.h"
#include "ps2.h"
#include "shell.h"
#include "acpi.h"
#include "gdt.h"
#include "idt.h"
#include "irq.h"

const char* get_kernel_version(void) {
#ifdef KVERSION
    return KVERSION;
#else
    return "unknown";
#endif
}

void kernel_main(KernelBootInfo* boot_info);
void _start(KernelBootInfo* boot_info) {
    kernel_main(boot_info); // Start Kernel
    panic("kernel_main Returned!"); // Shouldn't go here
}
#ifdef CONFIG_TEXT_TERM_SUPPORT
static TextTerminal* term;   // draw_ui()/term_* 使用，GOP 关闭时无引用
#endif
static KernelConfig config;
static ShellContext sctx;
void parse_cmdline(const char *cmdline) {
    char *cmdline_copy;
    char *token;
    char *saveptr = NULL;
    char buf[256];
    
    // 复制 cmdline（因为 strtok 会修改字符串）
    strncpy(buf, cmdline, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    
    cmdline_copy = buf;
    
    // 用空格分割
    token = strtok_r(cmdline_copy, " ", &saveptr);
    while (token != NULL) {
        // 检查参数
        if (strcmp(token, "debug") == 0) {
            config.loglevel = LOGLEVEL_DEBUG;
        } else if (strcmp(token, "quiet") == 0) {
            config.loglevel = LOGLEVEL_ERR;
        } else if (strncmp(token, "loglevel=", 9) == 0) {
            int level = atoi(token + 9);
            config.loglevel = level;
        } else if (strcmp(token, "nowait") == 0) {
            config.nowait = 1;
        } else if (strcmp(token, "nogui") == 0) {
            config.nogui = 1;
        } else if (strncmp(token, "printk.timestamp=", 17) == 0) {
            int t = atoi(token + 17);
            config.printk_timestamp = t;
        }
        token = strtok_r(NULL, " ", &saveptr);
    }
}
void default_config(void) {
    #ifdef CONFIG_DEBUG_KERNEL
    config.loglevel = LOGLEVEL_DEBUG;
    #else
    config.loglevel = LOGLEVEL_INFO;
    #endif
    config.nowait = 0;
    config.nogui = 0;
#ifdef CONFIG_PRINTK_TIMESTAMP
    config.printk_timestamp = 1;
#else
    config.printk_timestamp = 0;
#endif
}
void apply_config(void) {
    printk_set_level(config.loglevel);
    printk_timestamp_enable(config.printk_timestamp);
}
void kernel_main(KernelBootInfo* boot_info) {
    default_config();
    cpu_freq_init();
    printk_init();
    // 接管 CPU 描述符表：GDT 必须在 IDT 之前加载（IDT 门引用内核代码段选择子）
    gdt_init();
    idt_init();
    sctx.boot_info = boot_info;
    sctx.term = NULL;
#ifdef CONFIG_GOP_SUPPORT
    if (gop_init(&boot_info)) {
#ifdef CONFIG_TEXT_TERM_SUPPORT
        term = term_init(boot_info);
        sctx.term = term;
        printk_init_textterm(term);
#endif
    }
#endif
    char cmdline_ascii[256];
    char vendor_ascii[256];
    
    // Convert UEFI wide strings to ASCII for printk
    uefi_wstr_to_ascii((const unsigned short*)boot_info->cmdline, cmdline_ascii, sizeof(cmdline_ascii));
    uefi_wstr_to_ascii((const unsigned short*)boot_info->firmware_vendor, vendor_ascii, sizeof(vendor_ascii));
    parse_cmdline(cmdline_ascii);
    apply_config();
    sctx.config = &config;
    printk_level(LOGLEVEL_INFO, "Starting MyOS Kernel v%s with cmdline: %s\n", get_kernel_version(), cmdline_ascii);
    printk_level(LOGLEVEL_INFO, "Firmware Vendor: %s\n", vendor_ascii);
    printk_level(LOGLEVEL_INFO, "Running on: %s\n", vm_type_to_string(detect_vm_type()));
#ifdef CONFIG_ACPI
    acpi_init(boot_info->rsdp);
#endif
#ifdef CONFIG_PS2_KEYBOARD
    ps2_init();
#endif
#ifdef CONFIG_TEXT_TERM_SUPPORT
    term_print_color(term, "========================================\n", 
                     COLOR_CYAN, COLOR_BLACK);
    char buf[64];
    snprintf(buf, sizeof(buf), "        MyOS Kernel %s\n", get_kernel_version());
    term_print_color(term, buf,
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

    // 所有初始化（含 printk/PS2/PIC）完成后才开中断
    irq_init();
    __asm__ volatile ("sti");
    #ifdef CONFIG_SHELL
    shell_main(&sctx);
    #else
    #ifdef CONFIG_TEXT_TERM_SUPPORT
    unsigned long long tick = 0;
    int count = 0;
    if (config.nowait) {
        if (!config.nogui) term_print(term, "$ startui\n");
    } else {
        while (count <= 15) {
            tick += 150;
            term_update_cursor(term, tick);
            if (tick % 2000 == 0) printk_level(LOGLEVEL_DEBUG, "Count: %d", count++);
            if (count > 15 && !config.nogui) term_print(term, "$ startui\n");
            
            // 简单的延迟
            sleep(100);
        }
    }
    #endif
    #ifdef CONFIG_GOP_SUPPORT
    if (!config.nogui) {
        printk_level(LOGLEVEL_DEBUG, "Drawing UI...");
        draw_ui(boot_info);
    } else {
    #endif
    printk("No GUI Available");
    #ifdef CONFIG_GOP_SUPPORT
    }
    #endif
    #ifdef CONFIG_TEXT_TERM_SUPPORT
    tick = 0;
    while (1) {
        tick += 15;
        term_update_cursor(term, tick);
        // 简单的延迟
        #ifdef CONFIG_PS2_KEYBOARD
        if (ps2_poll_has_key()) {
            char key = ps2_scancode_to_ascii(ps2_poll_read());
            if (key != 0) term_putchar(term, key);
            //printk("poll: 0x%x\n", ps2_poll_read());
        }
        #endif
        sleep(20);
    }
    #else
    while(1) __asm__ volatile ("hlt");
    #endif
    #endif
}
#ifdef CONFIG_GOP_SUPPORT
// Placeholder
void draw_ui(KernelBootInfo* info) {
    if (info->fb.base == (unsigned long long)NULL) {
        panic("GOP not initialized! Cannot continue!");
    }
    // 背景色
    gop_fill_screen(info, 0x00103060);

    // 顶部任务栏
    gop_draw_rect(info, 0, 0, info->fb.width, 30, 0x00404040);

    // 开始菜单按钮（带文字）
    gop_draw_rect(info, 10, 6, 18, 18, 0x00FF00);

    char version_str[32];
    snprintf(version_str, 32, "MyOS v%s", get_kernel_version());
    // 顶部任务栏文字
    gop_print(info, 40, 8, version_str, 0x00FFFFFF, 0x00404040);

    // 时间显示（右上角）
    gop_print(info, info->fb.width - 150, 8, "00:00:00", 0x00FFFFFF, 0x00404040);

    // 主窗口边框
    gop_draw_rect(info, 10, 40, info->fb.width - 20, info->fb.height - 100, 0x00FFFFFF);

    // 窗口标题栏
    gop_draw_rect(info, 10, 40, info->fb.width - 20, 25, 0x00444488);
    gop_print(info, 20, 46, "MyOS Desktop", 0x00FFFFFF, 0x00444488);

    // 窗口内容区域
    gop_draw_rect(info, 12, 67, info->fb.width - 24, info->fb.height - 149, 0x00000000);

    // 内容区域文字（带颜色）
    gop_print(info, 20, 80, "Welcome to MyOS!", 0x00FFFFFF, 0x00000000);
    gop_print(info, 20, 100, "GOP Text Rendering System works!", 0x0000FFFF, 0x00000000);
    //gop_print(info, 20, 120, "CPU Frequency: ??? MHz", 0x0000FF00, 0x00000000);

    // CPU 频率信息（带颜色）
    unsigned long freq = get_cpu_freq();
    char freq_str[32];
    snprintf(freq_str, 32, "CPU Frequency: %lu MHz", freq);
    gop_print(info, 20, 120, freq_str, 0x0000FF00, 0x00000000);

    // 虚拟机信息
    printk_init_textterm(NULL);
    vm_type_t vm = detect_vm_type(); // Will use printk
#ifdef CONFIG_TEXT_TERM_SUPPORT
    printk_init_textterm(term);
#endif
    const char* vm_name = vm_type_to_string(vm);
    char vm_str[64];
    snprintf(vm_str, 64, "Running on: %s", vm_name);
    gop_print(info, 20, 140, vm_str, 0x00FFAA00, 0x00000000);

    // 系统信息
    gop_print(info, 20, 160, "System Information:", 0x00FFFF00, 0x00000000);

    char res_str[64];
    snprintf(res_str, 64, "Display: %ux%u", info->fb.width, info->fb.height);
    gop_print(info, 30, 180, res_str, 0x00CCCCCC, 0x00000000);
    gop_print(info, 20, 200, "Press 'q' to exit", 0x00FFFFFF, 0x00000000);

    // 彩色渐变条
    for (int i = 0; i < 50; i++) {
        unsigned int color = 0x0000FF + (i * 0x000200);
        gop_draw_rect(info, 200 + i * 4, 75, 3, 20, color);
    }

    // 底部按钮（带文字）
    gop_draw_rect(info, 100, info->fb.height - 60, 120, 40, 0x00AA00);
    gop_print(info, 110, info->fb.height - 52, "OK", 0x00FFFFFF, 0x00AA00);

    gop_draw_rect(info, 300, info->fb.height - 60, 120, 40, 0x00AA00);
    gop_print(info, 310, info->fb.height - 52, "Cancel", 0x00FFFFFF, 0x00AA00);

    // 右下角系统信息
    gop_draw_rect(info, info->fb.width - 80, 6, 60, 18, 0x00FF8800);
    gop_print(info, info->fb.width - 75, 8, "MyOS", 0x00FFFFFF, 0x00FF8800);

    // 底部状态栏
    gop_draw_rect(info, 0, info->fb.height - 30, info->fb.width, 30, 0x00303030);
    gop_print(info, 10, info->fb.height - 22, "Ready", 0x00AAAAAA, 0x00303030);

    // 右下角状态信息
#ifdef CONFIG_TEXT_TERM_SUPPORT
    char status_str[64];
    snprintf(status_str, 64, "Terminal: %ux%u", term->cols, term->rows);
    gop_print(info, info->fb.width - 200, info->fb.height - 22, status_str, 0x00AAAAAA, 0x00303030);
#else
    gop_print(info, info->fb.width - 200, info->fb.height - 22, "Terminal: not available", 0x00AAAAAA, 0x00303030);
#endif
}
#endif
