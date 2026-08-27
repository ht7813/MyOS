// SPDX-License-Identifier: GPL-2.0-only
// src/shell.c

#ifndef __KERNEL__
#error This is Kernel Source, DO NOT Compile Directly, Use make instead
#endif

#include "printk.h"
#include "ps2.h"
#include "stdlib.h"
#include "kernel.h"
#include "shell.h"
#include "reboot.h"
#include "cpu_freq.h"
#define SHELL_MAX_CMD 256
#define SHELL_MAX_ARGS 16

static ShellContext* ctx;

// 命令结构
typedef struct {
    const char *name;
    void (*func)(int argc, char **argv);
    const char *help;
} shell_cmd_t;

// 命令列表（后面再注册）
static shell_cmd_t cmd_list[16];
static int cmd_count = 0;

// 注册命令
void shell_register_cmd(const char *name, void (*func)(int argc, char **argv), const char *help) {
    cmd_list[cmd_count].name = name;
    cmd_list[cmd_count].func = func;
    cmd_list[cmd_count].help = help;
    cmd_count++;
}

// 查找命令
static shell_cmd_t *shell_find_cmd(const char *name) {
    for (int i = 0; i < cmd_count; i++) {
        if (strcmp(cmd_list[i].name, name) == 0) {
            return &cmd_list[i];
        }
    }
    return NULL;
}

// 分割命令（简易版）
static int shell_parse_cmd(char *buf, char **argv) {
    int argc = 0;
    char *p = buf;
    
    // 跳过开头的空格
    while (*p == ' ') p++;
    
    while (*p && argc < SHELL_MAX_ARGS) {
        argv[argc++] = p;
        while (*p && *p != ' ') p++;
        if (*p) {
            *p = '\0';
            p++;
            while (*p == ' ') p++;
        }
    }
    return argc;
}

void shell_cmd_help(int argc, char **argv) {
    (void)argc;
    (void)argv;
    printk("Available commands:\n");
    for (int i = 0; i < cmd_count; i++) {
        printk("  %s - %s\n", cmd_list[i].name, cmd_list[i].help);
    }
}

// clear
void shell_cmd_clear(int argc, char **argv) {
    (void)argc;
    (void)argv;
    // 简单清屏：利用终端功能
    printk("\033[2J\033[H");
    #ifdef CONFIG_TEXT_TERM_SUPPORT
    if (ctx->term != NULL) term_clear(ctx->term);
    #endif
}

// reboot
void shell_cmd_reboot(int argc, char **argv) {
    (void)argc;
    (void)argv;
    reboot();
}

void shell_cmd_halt(int argc, char **argv) {
    (void)argc;
    (void)argv;
    halt();
}

void shell_cmd_poweroff(int argc, char **argv) {
    (void)argc;
    (void)argv;
    poweroff();
}

// version
void shell_cmd_version(int argc, char **argv) {
    (void)argc;
    (void)argv;
    printk("MyOS Kernel %s\n", get_kernel_version());
    printk("Build: %s %s\n", __DATE__, __TIME__);
}

// echo
void shell_cmd_echo(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        printk("%s", argv[i]);
        if (i < argc - 1) printk(" ");
    }
    printk("\n");
}

// 查看 CPU 信息
void shell_cmd_cpuinfo(int argc, char **argv) {
    (void)argc;
    (void)argv;
    printk("CPU Frequency: %lu MHz\n", get_cpu_freq());
}

// 测试键盘
void shell_cmd_keytest(int argc, char **argv) {
    (void)argc;
    (void)argv;
    printk("Press any key (ESC to exit)...\n");
    while (1) {
        if (!ps2_poll_has_key()) {
            sleep(20);
            continue;
        }
        uint8_t c = ps2_poll_read();
        if (c == 0x01) break;  // ESC
        printk("scancode: 0x%x\n", c);
    }
    printk("\n");
}

void shell_cmd_startui(int argc, char **argv) {
    (void)argc;
    (void)argv;
    #ifdef CONFIG_GOP_SUPPORT
    if (!ctx->config->nogui) {
        printk("Warning: After Start UI, You CANNOT back here. You MUST reset to restore.\n");
        printk("Are you sure? (y/n)");
        char c;
        while (1)
        {
            if (ps2_poll_has_key()) {
                c = ps2_scancode_to_ascii(ps2_poll_read());
                if (c == 'y' || c == 'n' || c == 'Y' || c == 'N') break;
            }
            sleep(20);
        }
        char r[3] = { c, '\n', '\0' };
        printk(r);
        if (c == 'y' || c == 'Y') {
            draw_ui(ctx->boot_info);
            while (1)
            {
                __asm__ volatile ("hlt");
            }
            
        }else {
            printk("Not Confirmed\n");
        }
    } else {
    #endif
    printk("No GUI Available\n");
    #ifdef CONFIG_GOP_SUPPORT
    }
    #endif
}

// Shell 主循环
void shell_main(ShellContext* _ctx) {
    ctx = _ctx;
    char buf[SHELL_MAX_CMD];
    char *argv[SHELL_MAX_ARGS];
    int idx = 0;
    
    // 注册内置命令
    shell_register_cmd("help", shell_cmd_help, "Show available commands");
    shell_register_cmd("clear", shell_cmd_clear, "Clear screen");
    shell_register_cmd("reboot", shell_cmd_reboot, "Reboot system");
    shell_register_cmd("halt", shell_cmd_halt, "Halt system");
    shell_register_cmd("poweroff", shell_cmd_poweroff, "Poweroff system");
    shell_register_cmd("version", shell_cmd_version, "Show kernel version");
    shell_register_cmd("echo", shell_cmd_echo, "Echo arguments");
    shell_register_cmd("cpuinfo", shell_cmd_cpuinfo, "Show CPU Info");
    shell_register_cmd("keytest", shell_cmd_keytest, "Test Keyboard");
    shell_register_cmd("startui", shell_cmd_startui, "Start a UI");
    
    printk("\n");
    printk("========================================\n");
    printk("        MyOS Shell v0.1\n");
    printk("        Type 'help' for commands\n");
    printk("========================================\n");
    
    while (1) {
        // 显示提示符
        printk("\nMyOS> ");
        
        // 读取输入
        idx = 0;
        memset(buf, 0, sizeof(buf));
        #ifdef CONFIG_TEXT_TERM_SUPPORT
        unsigned long long tick = 0;
        #endif
        
        while (1) {
            #ifdef CONFIG_TEXT_TERM_SUPPORT
            tick += 15;
            if (ctx->term != NULL) term_update_cursor(ctx->term, tick);
            #endif
            if (ps2_poll_has_key()) {
                char c = ps2_scancode_to_ascii(ps2_poll_read());  // 从 PS/2 读字符（注意：可能是阻塞的）
                
                if (c == '\n' || c == '\r') {
                    printk("\n");
                    break;
                }
                else if (c == '\b') {
                    if (idx > 0) {
                        idx--;
                        printk("\b \b");
                    }
                }
                else if (c >= 0x20 && c < 0x7F) {
                    buf[idx++] = c;
                    printk("%c", c);
                    if (idx >= SHELL_MAX_CMD - 1) break;
                }
            }
            sleep(20);
        }
        
        buf[idx] = '\0';
        
        // 空命令跳过
        if (idx == 0) continue;
        
        // 解析命令
        int argc = shell_parse_cmd(buf, argv);
        if (argc == 0) continue;
        
        // 查找并执行
        shell_cmd_t *cmd = shell_find_cmd(argv[0]);
        if (cmd) {
            cmd->func(argc, argv);
        } else {
            printk("Unknown command: '%s'\n", argv[0]);
            printk("Type 'help' for available commands.\n");
        }
    }
}