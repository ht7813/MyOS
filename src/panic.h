// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "printk.h"
#include "stdlib.h"

// ============ Panic 函数 ============
__attribute__((noreturn)) void panic(const char *fmt, ...);


// ============ 辅助宏 ============
#define BUG() panic("BUG at %s:%d\n", __FILE__, __LINE__)
#define BUG_ON(cond)                                                                               \
  do {                                                                                             \
    if (cond)                                                                                      \
      BUG();                                                                                       \
  } while (0)

#define WARN_ON(cond)                                                                              \
  do {                                                                                             \
    if (cond) {                                                                                    \
      printk(KERN_WARNING "WARNING at %s:%d\n", __FILE__, __LINE__);                               \
    }                                                                                              \
  } while (0)

// ============ 断言 ============
#define ASSERT(cond)                                                                               \
  do {                                                                                             \
    if (!(cond)) {                                                                                 \
      panic("Assertion failed: %s at %s:%d\n", #cond, __FILE__, __LINE__);                         \
    }                                                                                              \
  } while (0)
