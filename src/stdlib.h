// SPDX-License-Identifier: GPL-2.0-only
// Stdlib for kernel internel
// DO NOT include it to your program
#pragma once

#ifndef __KERNEL__
#error This is for kernel internal only
#endif
typedef __builtin_va_list va_list;
#define va_start(v, l)   __builtin_va_start(v, l)
#define va_arg(v, t)     __builtin_va_arg(v, t)
#define va_end(v)        __builtin_va_end(v)
typedef unsigned int size_t;
typedef signed int ssize_t;
typedef unsigned long int	uintptr_t;
typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef signed short int int16_t;
typedef unsigned short int uint16_t;
typedef signed int int32_t;
typedef unsigned int uint32_t;
typedef signed long int int64_t;
typedef unsigned long int uint64_t;

void* memcpy(void* dest, const void* src, unsigned int n);
void *memset(void *s, int c, size_t n);
void *memmove(void *dest, const void *src, size_t n);
int memcmp(const void *s1, const void *s2, size_t n);
void memset_zero(void *buf, size_t size);
size_t strlen(const char *s);
char *strcpy(char *dest, const char *src);
char *strncpy(char *dest, const char *src, size_t n);
int strcmp(const char *s1, const char *s2);
int strncmp(const char *s1, const char *s2, size_t n);
char *strcat(char *dest, const char *src);
char *strchr(const char *s, int c);
void itoa(int n, char *buf, int base);
void utoa(unsigned int n, char *buf, int base);
void uefi_wstr_to_ascii(const unsigned short *wstr, char *out, size_t max_len);
int vsnprintf(char *buf, size_t size, const char *fmt, va_list args);
int snprintf(char *buf, size_t size, const char *fmt, ...);
char *strtok_r(char *str, const char *delim, char **saveptr);
char *strtok(char *str, const char *delim);
int atoi(const char *str);
void sleep(uint64_t ms);