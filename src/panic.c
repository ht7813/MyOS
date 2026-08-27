// panic.c
#include "panic.h"
#include "printk.h"
#include <autoconf.h>

// ============ 全局状态 ============
static int panic_in_progress = 0;

// ============ 核心 Panic 实现 ============
__attribute__((noreturn))
void panic(const char *fmt, ...) {
    // 防止递归 panic
    if (panic_in_progress) {
        printk("Double panic! Halting...\n");
        __asm__("cli");
        while(1) __asm__("hlt");
    }
    panic_in_progress = 1;
    
    // 1. 打印 Panic 信息
    printk("\n");
    printk("========================================\n");
    printk("         KERNEL PANIC!                 \n");
    printk("========================================\n");
    printk("\n");
    
    // 2. 打印格式化消息
    if (fmt) {
        va_list args;
        va_start(args, fmt);
        vprintk(fmt, args);
        va_end(args);
    } else {
        printk("No message\n");
    }

    printk("\n");
    printk("========================================\n");
    printk("System halted. Press reset to restart.\n");
    
    // 6. 确保输出完成（小延迟）
    for (volatile int i = 0; i < 100000; i++) {
        __asm__ volatile ("pause");
    }
    
    // 7. 触发调试器断点（如果连接了 GDB）
#ifdef CONFIG_DEBUG_KERNEL
    __asm__ volatile ("int3");
#endif
    
    // 8. 彻底停止
    __asm__ volatile ("cli");
    while(1) {
        __asm__ volatile ("hlt");
    }
}
