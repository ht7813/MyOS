// SPDX-License-Identifier: GPL-2.0-only
#include "printk.h"
#include "uart/uart.h"
#include "text_terminal.h"
#include "stdlib.h"
#include "io.h"
#include "cpu_freq.h"
#include "kernel.h"
#include <autoconf.h>

static TextTerminal* textterm = NULL;

// ============ 配置 ============
#define PRINTK_BUFFER_SIZE  512

// ============ 全局状态 ============
static int log_level = LOGLEVEL_INFO;
#ifdef CONFIG_PRINTK_TIMESTAMP
static int timestamp_enabled = 1;
#else
static int timestamp_enabled = 0;
#endif
static unsigned long long boot_time_ticks = 0;  // 从启动开始的 tick 数

// ============ 获取时间戳（简单实现） ============
// 注意：这里用 CPU 的 TSC（时间戳计数器）作为时间源
// 需要根据你的平台调整
static unsigned long long get_timestamp_ms(void) {
    uint64_t tsc = rdtsc();
    // Guess What's Your cpu's frequency?
    return tsc / (get_cpu_freq() * 1000);  // 2GHz -> 毫秒
}

// ============ 格式化输出（内部函数） ============
static void printk_putc(char c) {
    // 使用你的 uart_putc（内联汇编版本）
    #ifdef CONFIG_UART_SUPPORT
    uart_putc(c);
    #endif
    #ifdef CONFIG_TEXT_TERM_SUPPORT
    if (textterm != NULL) term_putchar(textterm, c);
    #endif
    (void)c;   // 无任何输出后端时（randconfig）避免 -Wunused-parameter
}

static void printk_puts(const char *s) {
    while (*s) {
        printk_putc(*s++);
    }
}

// ============ 日志级别名称 ============
static const char *level_names[] = {
    [0] = "EMERG",
    [1] = "ALERT",
    [2] = "CRIT",
    [3] = "ERR",
    [4] = "WARNING",
    [5] = "NOTICE",
    [6] = "INFO",
    [7] = "DEBUG",
};

// ============ 核心 printk 实现 ============

int vprintk(const char *fmt, va_list args) {
    char buf[PRINTK_BUFFER_SIZE];
    int ret;
    ret = vsnprintf(buf, sizeof(buf), fmt, args);
    if (ret > 0) {
        // 整条消息原子输出：避免 IRQ/异常上下文的 printk 与 shell 输出交错
        uint64_t flags = irq_save();
        printk_puts(buf);
        irq_restore(flags);
    }
    return ret;
}

int printk(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int ret = vprintk(fmt, args);
    va_end(args);
    return ret;
}

// ============ 带日志级别的 printk ============
int printk_level(int level, const char *fmt, ...) {
    char buf[PRINTK_BUFFER_SIZE];
    char timestamp_buf[32];
    char level_buf[16];
    int ret;
    int offset = 0;
    
    // 检查日志级别
    if (level > log_level) {
        return 0;  // No output for lower levels
    }
    
    // ========== 1. 添加时间戳 ==========
    if (timestamp_enabled) {
        uint64_t ms = get_timestamp_ms() - boot_time_ticks;
        uint64_t sec = ms / 1000;
        uint64_t msec = ms % 1000;
        // The snprintf function only has basic support for %llu
        int len = snprintf(timestamp_buf, sizeof(timestamp_buf), 
                          "[%llu.%llu] ", sec, msec);
        for (int i = 0; i < len && i < (int)sizeof(timestamp_buf); i++) {
            buf[offset++] = timestamp_buf[i];
        }
    }
    
    // ========== 2. 添加日志级别 ==========
    if (level >= 0 && level <= 7) {
        // 带颜色的日志级别（终端支持 ANSI）
        int len = snprintf(level_buf, sizeof(level_buf), 
                          "<%s> ", level_names[level]);
        for (int i = 0; i < len && i < (int)sizeof(level_buf); i++) {
            buf[offset++] = level_buf[i];
        }
    }
    
    // ========== 3. 格式化用户消息 ==========
    va_list args;
    va_start(args, fmt);
    ret = vsnprintf(buf + offset, sizeof(buf) - offset, fmt, args);
    va_end(args);
    
    if (ret > 0) {
        // 与 vprintk 一致：UART 与终端输出同处一个临界区
        uint64_t flags = irq_save();
        // 输出到 COM1
        printk_puts(buf);
        // 确保换行
        if (buf[offset + ret - 1] != '\n') {
            printk_putc('\n');
        }
        irq_restore(flags);
    }
    
    return offset + ret;
}

void printk_timestamp_enable(int enable) {
    timestamp_enabled = enable ? 1 : 0;
}
// ============ API 函数 ============
void printk_init(void) {    
    // 获取启动时间
    boot_time_ticks = get_timestamp_ms();
    
    // 输出启动信息
    printk_level(LOGLEVEL_INFO, "printk initialized\n");
}
void printk_init_textterm(TextTerminal* term) {
    textterm = term;
}

void printk_set_level(int level) {
    if (level < 0) level = 0;
    if (level > 7) level = 7;
    log_level = level;
}

int printk_get_level(void) {
    return log_level;
}