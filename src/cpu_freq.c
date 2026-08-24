// SPDX-License-Identifier: GPL-2.0-only
#include "stdlib.h"
#include "io.h"

#define PIT_CHANNEL0  0x40
#define PIT_CMD       0x43
#define PIT_FREQ      1193182

static unsigned long g_cpu_freq_mhz = 0;

static inline uint64_t read_tsc(void) {
    uint32_t low, high;
    __asm__ volatile ("rdtsc" : "=a"(low), "=d"(high));
    return ((uint64_t)high << 32) | low;
}

static uint16_t pit_read_counter(void) {
    uint16_t value;
    outb(PIT_CMD, 0x00);
    value = inb(PIT_CHANNEL0);
    value |= inb(PIT_CHANNEL0) << 8;
    return value;
}

static void pit_wait_overflow(void) {
    uint16_t prev = pit_read_counter();
    uint16_t curr;
    
    do {
        curr = pit_read_counter();
        if (curr > prev) break;
        prev = curr;
    } while (1);
}

static unsigned long calibrate_with_pit(void) {
    // 设置 PIT 模式
    outb(PIT_CMD, 0x30);
    outb(PIT_CHANNEL0, 0xFF);
    outb(PIT_CHANNEL0, 0xFF);
    
    uint64_t tsc_start = read_tsc();
    pit_wait_overflow();
    uint64_t tsc_end = read_tsc();
    
    // 计算频率
    uint64_t tsc_delta = tsc_end - tsc_start;
    // 65536 个 PIT 周期（从 65535 到 0）
    double time_seconds = 65536.0 / PIT_FREQ;
    double freq_hz = tsc_delta / time_seconds;
    
    return (unsigned long)(freq_hz / 1000000);
}

static unsigned long cpuid_get_freq(void) {
    uint32_t eax, ebx, ecx, edx;
    
    __asm__ volatile (
        "cpuid"
        : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
        : "a"(0x16)
    );
    
    if (eax != 0) {
        return eax;
    }
    return 0;
}

// 主检测函数
unsigned long cpu_freq_init(void) {
    unsigned long freq = 0;
    
    // 优先使用 CPUID
    freq = cpuid_get_freq();
    if (freq > 0) {
        g_cpu_freq_mhz = freq;
        return freq;
    }
    
    // 使用 PIT 校准
    freq = calibrate_with_pit();
    if (freq > 0 && freq < 10000) {  // 合理范围：10MHz - 10GHz
        g_cpu_freq_mhz = freq;
        return freq;
    }
    
    // 回退默认值
    g_cpu_freq_mhz = 2000;  // 假设 2GHz
    return g_cpu_freq_mhz;
}

unsigned long get_cpu_freq(void) {
    return g_cpu_freq_mhz;
}