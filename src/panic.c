// panic.c
#include "panic.h"
#include "printk.h"
#include "kernel.h"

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
        printk(fmt);
    } else {
        printk("No message\n");
    }

    printk("\n");
    printk("========================================\n");
    printk("System halted. Press reset to restart.\n");
    
    // 6. 确保输出完成（小延迟）
    for (int i = 0; i < 100000; i++) {
        __asm__("pause");
    }
    
    // 7. 触发调试器断点（如果连接了 GDB）
    __asm__("int3");
    
    // 8. 彻底停止
    __asm__("cli");
    while(1) {
        __asm__("hlt");
    }
}

// ============ 简化版（用于早期启动） ============
__attribute__((noreturn))
void panic_simple(const char *msg) {
    // 直接用串口输出，不依赖 printk（可能还没初始化）
    const char *p = msg;
    while (*p) {
        __asm__ volatile (
            "mov $0x3F8, %%dx\n"
            "mov %0, %%al\n"
            "out %%al, %%dx\n"
            :
            : "r"(*p++)
            : "rdx", "rax"
        );
    }
    
    __asm__("cli");
    while(1) __asm__("hlt");
}