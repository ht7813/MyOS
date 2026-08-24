// SPDX-License-Identifier: GPL-2.0-only
#include "stdlib.h"
#include "gop.h"
#include "gop_text.h"
#include <autoconf.h>
#include "printk.h"
#include "panic.h"
void kernel_main(KernelBootInfo* boot_info);
void draw_ui(KernelBootInfo* info);
void _start(KernelBootInfo* boot_info) {
    kernel_main(boot_info); // Start Kernel
    __asm__("int3"); // Shouldn't go here
}
void kernel_main(KernelBootInfo* boot_info) {
    printk_init();
    printk_set_level(LOGLEVEL_DEBUG); 
    char cmdline_ascii[256];
    char vendor_ascii[256];
    
    // Convert UEFI wide strings to ASCII for printk
    uefi_wstr_to_ascii((const unsigned short*)boot_info->cmdline, cmdline_ascii, sizeof(cmdline_ascii));
    uefi_wstr_to_ascii((const unsigned short*)boot_info->firmware_vendor, vendor_ascii, sizeof(vendor_ascii));
    printk_level(LOGLEVEL_INFO, "Starting MyOS Kernel 0.0.1 with cmdline: %s\n", cmdline_ascii);
    printk_level(LOGLEVEL_INFO, "Firmware Vendor: %s\n", vendor_ascii);
#if CONFIG_GOP_SUPPORT
    if (!gop_init(&boot_info)) {
        panic("GOP not available! Cannot continue.\n");
    }
    ASSERT(boot_info->fb.base != (unsigned long long)NULL);
    printk_level(LOGLEVEL_DEBUG, "Drawing UI...\n");
    draw_ui(boot_info);
    //gop_fill_screen(boot_info, 0x000000);  // 黑色

    // 测试字符渲染
    gop_print(boot_info, 10, 10, "Hello, MyOS!\n", 0x00FFFFFF, 0x00000000);
    gop_print(boot_info, 10, 30, "GOP Text Rendering System works!\n", 0x0000FF00, 0x00000000);
    gop_print(boot_info, 10, 50, "Font rendering test", 0x00FF0000, 0x00000000);
#endif

    __asm__("cli");
    while(1) __asm__("hlt");
}
#if CONFIG_GOP_SUPPORT
// Placeholder
void draw_ui(KernelBootInfo* info) {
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
