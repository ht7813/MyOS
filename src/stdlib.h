// SPDX-License-Identifier: GPL-2.0-only
// Stdlib for kernel internel
// DO NOT include it to your program
#pragma once
typedef __builtin_va_list va_list;
#define va_start(v, l)   __builtin_va_start(v, l)
#define va_arg(v, t)     __builtin_va_arg(v, t)
#define va_end(v)        __builtin_va_end(v)
typedef unsigned int size_t;
typedef signed int ssize_t;

void* memcpy(void* dest, const void* src, unsigned int n);
void memset_zero(void *buf, size_t size);
void uefi_wstr_to_ascii(const unsigned short *wstr, char *out, size_t max_len);
int snprintf(char *buf, size_t size, const char *fmt, ...);