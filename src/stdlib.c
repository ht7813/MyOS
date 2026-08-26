// SPDX-License-Identifier: GPL-2.0-only
#include "stdlib.h"
#include "kernel.h"
#include "cpu_freq.h"

// ============ 内存操作 ============

void *memset(void *s, int c, size_t n) {
    unsigned char *p = (unsigned char *)s;
    
    // 优化：按 8 字节对齐写入
    if (n >= 8 && ((uintptr_t)p & 7) == 0) {
        uint64_t *p64 = (uint64_t *)p;
        uint64_t val = (uint64_t)(unsigned char)c;
        val |= val << 8;
        val |= val << 16;
        val |= val << 32;
        
        while (n >= 8) {
            *p64++ = val;
            n -= 8;
        }
        p = (unsigned char *)p64;
    }
    
    // 剩余字节
    while (n--) {
        *p++ = (unsigned char)c;
    }
    
    return s;
}

void *memcpy(void *dest, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dest;
    const unsigned char *s = (const unsigned char *)src;
    
    if (d == s || n == 0) return dest;
    
    // 按 8 字节对齐复制（提高效率）
    if (n >= 8 && ((uintptr_t)d & 7) == 0 && ((uintptr_t)s & 7) == 0) {
        uint64_t *d64 = (uint64_t *)d;
        const uint64_t *s64 = (const uint64_t *)s;
        
        while (n >= 8) {
            *d64++ = *s64++;
            n -= 8;
        }
        d = (unsigned char *)d64;
        s = (const unsigned char *)s64;
    }
    
    // 剩余字节
    while (n--) {
        *d++ = *s++;
    }
    
    return dest;
}

void *memmove(void *dest, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dest;
    const unsigned char *s = (const unsigned char *)src;
    
    if (d == s || n == 0) return dest;
    
    // 如果重叠，从后往前复制
    if (d > s && d < s + n) {
        d += n;
        s += n;
        while (n--) {
            *--d = *--s;
        }
    } else {
        // 不重叠，从前往后复制
        while (n--) {
            *d++ = *s++;
        }
    }
    
    return dest;
}

int memcmp(const void *s1, const void *s2, size_t n) {
    const unsigned char *p1 = (const unsigned char *)s1;
    const unsigned char *p2 = (const unsigned char *)s2;
    
    while (n--) {
        if (*p1 != *p2) {
            return *p1 - *p2;
        }
        p1++;
        p2++;
    }
    return 0;
}

// ============ 字符串操作 ============

size_t strlen(const char *s) {
    size_t len = 0;
    while (s[len]) len++;
    return len;
}

char *strcpy(char *dest, const char *src) {
    char *d = dest;
    while (*src) {
        *d++ = *src++;
    }
    *d = '\0';
    return dest;
}

char *strncpy(char *dest, const char *src, size_t n) {
    char *d = dest;
    size_t i = 0;
    
    while (i < n && *src) {
        *d++ = *src++;
        i++;
    }
    
    while (i < n) {
        *d++ = '\0';
        i++;
    }
    
    return dest;
}

int strcmp(const char *s1, const char *s2) {
    while (*s1 && *s2 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return (unsigned char)*s1 - (unsigned char)*s2;
}

int strncmp(const char *s1, const char *s2, size_t n) {
    size_t i;
    
    // 如果 n == 0，返回 0
    if (n == 0) {
        return 0;
    }
    
    // 比较前 n 个字符
    for (i = 0; i < n; i++) {
        unsigned char c1 = (unsigned char)s1[i];
        unsigned char c2 = (unsigned char)s2[i];
        
        if (c1 == '\0' || c2 == '\0' || c1 != c2) {
            return c1 - c2;
        }
    }
    
    return 0;
}

char *strcat(char *dest, const char *src) {
    char *d = dest;
    
    // 找到 dest 的结尾
    while (*d) d++;
    
    // 复制 src
    while (*src) {
        *d++ = *src++;
    }
    *d = '\0';
    
    return dest;
}

char *strchr(const char *s, int c) {
    while (*s) {
        if (*s == (char)c) return (char *)s;
        s++;
    }
    return NULL;
}

// ============ 转换函数 ============

void itoa(int n, char *buf, int base) {
    char *p = buf;
    char *q = buf;
    int tmp;
    int is_negative = 0;
    
    if (n == 0) {
        *p++ = '0';
        *p = '\0';
        return;
    }
    
    if (n < 0 && base == 10) {
        is_negative = 1;
        n = -n;
    }
    
    while (n > 0) {
        tmp = n % base;
        *p++ = (tmp < 10) ? '0' + tmp : 'a' + tmp - 10;
        n /= base;
    }
    
    if (is_negative) {
        *p++ = '-';
    }
    
    *p-- = '\0';
    
    // 反转字符串
    while (q < p) {
        tmp = *q;
        *q = *p;
        *p = tmp;
        q++;
        p--;
    }
}

void utoa(unsigned int n, char *buf, int base) {
    char *p = buf;
    char *q = buf;
    int tmp;
    
    if (n == 0) {
        *p++ = '0';
        *p = '\0';
        return;
    }
    
    while (n > 0) {
        tmp = n % base;
        *p++ = (tmp < 10) ? '0' + tmp : 'a' + tmp - 10;
        n /= base;
    }
    
    *p-- = '\0';
    
    // 反转
    while (q < p) {
        tmp = *q;
        *q = *p;
        *p = tmp;
        q++;
        p--;
    }
}

void memset_zero(void *buf, size_t size) {
    unsigned char *p = (unsigned char *)buf;
    while (size--) {
        *p++ = 0;
    }
}

void uefi_wstr_to_ascii(const unsigned short *wstr, char *out, size_t max_len) {
    size_t i = 0;
    while (wstr[i] && i < max_len - 1) {
        out[i] = (char)(wstr[i] & 0xFF);
        i++;
    }
    out[i] = '\0';
}

// ============ 内部上下文 ============
typedef struct {
    char *buf;
    size_t size;
    size_t index;
    size_t total;
} vsnprintf_ctx_t;

// ============ 字符输出 ============
static void vsnprintf_output_char(vsnprintf_ctx_t *ctx, char c) {
    ctx->total++;
    if (ctx->index < ctx->size - 1) {
        ctx->buf[ctx->index++] = c;
    }
}

static void vsnprintf_output_string(vsnprintf_ctx_t *ctx, const char *s) {
    if (!s) s = "(null)";
    while (*s) {
        vsnprintf_output_char(ctx, *s++);
    }
}

// ============ 十进制输出 ============
static void vsnprintf_output_dec(vsnprintf_ctx_t *ctx, unsigned long long num) {
    char temp[32];
    int i = 0;
    
    if (num == 0) {
        vsnprintf_output_char(ctx, '0');
        return;
    }
    
    while (num > 0) {
        temp[i++] = '0' + (num % 10);
        num /= 10;
    }
    
    while (i > 0) {
        vsnprintf_output_char(ctx, temp[--i]);
    }
}

static void vsnprintf_output_signed_dec(vsnprintf_ctx_t *ctx, long long num) {
    if (num < 0) {
        vsnprintf_output_char(ctx, '-');
        num = -num;
    }
    vsnprintf_output_dec(ctx, (unsigned long long)num);
}

// ============ 十六进制输出 ============
static void vsnprintf_output_hex(vsnprintf_ctx_t *ctx, unsigned long long num, int upper) {
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char temp[32];
    int i = 0;
    
    if (num == 0) {
        vsnprintf_output_char(ctx, '0');
        return;
    }
    
    while (num > 0) {
        temp[i++] = digits[num & 0xF];
        num >>= 4;
    }
    
    while (i > 0) {
        vsnprintf_output_char(ctx, temp[--i]);
    }
}

// ============ 指针输出 ============
static void vsnprintf_output_ptr(vsnprintf_ctx_t *ctx, void *ptr) {
    vsnprintf_output_string(ctx, "0x");
    vsnprintf_output_hex(ctx, (unsigned long long)ptr, 0);
}

// ============ 核心 vsnprintf ============
int vsnprintf(char *buf, size_t size, const char *fmt, va_list args) {
    vsnprintf_ctx_t ctx;
    ctx.buf = buf;
    ctx.size = size;
    ctx.index = 0;
    ctx.total = 0;
    
    if (size > 0) {
        buf[0] = '\0';
    }
    
    while (*fmt) {
        if (*fmt != '%') {
            vsnprintf_output_char(&ctx, *fmt++);
            continue;
        }
        
        fmt++;  // 跳过 '%'
        
        // ========== 处理修饰符（简化版） ==========
        int long_modifier = 0;
        int long_long_modifier = 0;
        
        // 处理 'l' 修饰符
        while (*fmt == 'l') {
            if (long_modifier == 0) {
                long_modifier = 1;
            } else if (long_modifier == 1) {
                long_long_modifier = 1;
            }
            fmt++;
        }
        
        // ========== 处理格式 ==========
        switch (*fmt) {
            case 's': {
                const char *s = va_arg(args, const char *);
                vsnprintf_output_string(&ctx, s);
                fmt++;
                break;
            }
            case 'd':
            case 'i': {
                if (long_long_modifier) {
                    long long num = va_arg(args, long long);
                    vsnprintf_output_signed_dec(&ctx, num);
                } else if (long_modifier) {
                    long num = va_arg(args, long);
                    vsnprintf_output_signed_dec(&ctx, num);
                } else {
                    int num = va_arg(args, int);
                    vsnprintf_output_signed_dec(&ctx, num);
                }
                fmt++;
                break;
            }
            case 'u': {
                if (long_long_modifier) {
                    unsigned long long num = va_arg(args, unsigned long long);
                    vsnprintf_output_dec(&ctx, num);
                } else if (long_modifier) {
                    unsigned long num = va_arg(args, unsigned long);
                    vsnprintf_output_dec(&ctx, num);
                } else {
                    unsigned int num = va_arg(args, unsigned int);
                    vsnprintf_output_dec(&ctx, num);
                }
                fmt++;
                break;
            }
            case 'x': {
                if (long_long_modifier) {
                    unsigned long long num = va_arg(args, unsigned long long);
                    vsnprintf_output_hex(&ctx, num, 0);
                } else if (long_modifier) {
                    unsigned long num = va_arg(args, unsigned long);
                    vsnprintf_output_hex(&ctx, num, 0);
                } else {
                    unsigned int num = va_arg(args, unsigned int);
                    vsnprintf_output_hex(&ctx, num, 0);
                }
                fmt++;
                break;
            }
            case 'X': {
                if (long_long_modifier) {
                    unsigned long long num = va_arg(args, unsigned long long);
                    vsnprintf_output_hex(&ctx, num, 1);
                } else if (long_modifier) {
                    unsigned long num = va_arg(args, unsigned long);
                    vsnprintf_output_hex(&ctx, num, 1);
                } else {
                    unsigned int num = va_arg(args, unsigned int);
                    vsnprintf_output_hex(&ctx, num, 1);
                }
                fmt++;
                break;
            }
            case 'p': {
                void *ptr = va_arg(args, void *);
                vsnprintf_output_ptr(&ctx, ptr);
                fmt++;
                break;
            }
            case 'c': {
                char c = (char)va_arg(args, int);
                vsnprintf_output_char(&ctx, c);
                fmt++;
                break;
            }
            case '%': {
                vsnprintf_output_char(&ctx, '%');
                fmt++;
                break;
            }
            default: {
                vsnprintf_output_char(&ctx, '%');
                vsnprintf_output_char(&ctx, *fmt);
                fmt++;
                break;
            }
        }
    }
    
    // 终止字符串
    if (ctx.size > 0) {
        if (ctx.index < ctx.size) {
            ctx.buf[ctx.index] = '\0';
        } else {
            ctx.buf[ctx.size - 1] = '\0';
        }
    }
    
    return (int)ctx.total;
}

// ============ snprintf 包装 ============
int snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list args;
    int ret;
    
    va_start(args, fmt);
    ret = vsnprintf(buf, size, fmt, args);
    va_end(args);
    
    return ret;
}

// 分割字符串
char *strtok_r(char *str, const char *delim, char **saveptr) {
    char *token_start;
    const char *d;
    //char *p;
    
    if (str == NULL) {
        str = *saveptr;
    }
    
    if (str == NULL || *str == '\0') {
        *saveptr = NULL;
        return NULL;
    }
    
    // 跳过开头的分隔符
    while (*str) {
        for (d = delim; *d; d++) {
            if (*str == *d) break;
        }
        if (*d == '\0') break;
        str++;
    }
    
    if (*str == '\0') {
        *saveptr = NULL;
        return NULL;
    }
    
    token_start = str;
    
    // 查找 token 的结束位置
    while (*str) {
        for (d = delim; *d; d++) {
            if (*str == *d) break;
        }
        if (*d != '\0') break;
        str++;
    }
    
    if (*str) {
        *str = '\0';
        *saveptr = str + 1;
    } else {
        *saveptr = NULL;
    }
    
    return token_start;
}

// 保留旧的 strtok（兼容）
char *strtok(char *str, const char *delim) {
    static char *saveptr = NULL;
    return strtok_r(str, delim, &saveptr);
}

int atoi(const char *str) {
    int result = 0;
    int sign = 1;
    int i = 0;
    
    // 跳过空格
    while (str[i] == ' ' || str[i] == '\t' || str[i] == '\n') {
        i++;
    }
    
    // 处理符号
    if (str[i] == '-') {
        sign = -1;
        i++;
    } else if (str[i] == '+') {
        i++;
    }
    
    // 转换数字
    while (str[i] >= '0' && str[i] <= '9') {
        result = result * 10 + (str[i] - '0');
        i++;
    }
    
    return sign * result;
}

void sleep(uint64_t ms) {
    uint64_t start = rdtsc();
    uint64_t target = start + ms * get_cpu_freq() * 1000;
    while (rdtsc() < target) {
        __asm__ volatile ("pause");
    }
}