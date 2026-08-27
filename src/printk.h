// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "text_terminal.h"
#include "stdlib.h"
// ============ 日志级别（与 Linux 一致） ============
#define KERN_EMERG      "<0>"   /* 系统不可用 */
#define KERN_ALERT      "<1>"   /* 需要立即采取行动 */
#define KERN_CRIT       "<2>"   /* 严重情况 */
#define KERN_ERR        "<3>"   /* 错误 */
#define KERN_WARNING    "<4>"   /* 警告 */
#define KERN_INFO       "<6>"   /* 信息 */
#define KERN_DEBUG      "<7>"   /* 调试 */

// ============ 日志级别（数字） ============
#define LOGLEVEL_EMERG   0
#define LOGLEVEL_ALERT   1
#define LOGLEVEL_CRIT    2
#define LOGLEVEL_ERR     3
#define LOGLEVEL_WARNING 4
#define LOGLEVEL_INFO    6
#define LOGLEVEL_DEBUG   7

// ============ 函数声明 ============
void printk_init(void);
void printk_init_textterm(TextTerminal* term);
int vprintk(const char *fmt, va_list args);
int printk(const char *fmt, ...);
int printk_level(int level, const char *fmt, ...);

// 设置日志级别（低于此级别的消息不输出）
void printk_set_level(int level);
int printk_get_level(void);

// 启用/禁用时间戳
void printk_timestamp_enable(int enable);