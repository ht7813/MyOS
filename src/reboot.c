// SPDX-License-Identifier: GPL-2.0-only

#include "reboot.h"
#include "io.h"
#include "printk.h"
#include "panic.h"
#include "stdlib.h"
#include "acpi.h"

void reboot(void) {
    printk_level(LOGLEVEL_INFO, "Rebooting...\n");
#ifdef CONFIG_ACPI
    if (acpi_reboot() == 0) {
        return;
    }
    
    // 方法 2：键盘控制器复位
    printk_level(LOGLEVEL_WARNING, "ACPI reset failed, trying legacy...\n");
#endif
    printk_level(LOGLEVEL_WARNING, "Warning: This may NOT WORK\n");

    // 方法 1：键盘控制器复位（传统）
    uint8_t good = 0x02;
    int timeout = 10000;

    while ((good & 0x02) && timeout--) {
        good = inb(0x64);
        sleep(20);
    }

    if (timeout > 0) {
        outb(0x64, 0xFE);
        // 如果成功，不会执行到这里
    }

    // 方法 2：三重故障（Triple Fault）
    printk_level(LOGLEVEL_ERR, "Keyboard controller reboot failed, trying triple-fault...\n");
    __asm__ volatile (
        "mov $0x3, %ax\n"
        "int $0x10\n"
    );

    // 方法 3：终极硬核
    printk_level(LOGLEVEL_EMERG, "Triple-fault failed");
    panic("All reset method failed");
}

void halt(void) {
    __asm__ volatile("cli");
    printk("System halted.\n");
    while (1)
    {
        __asm__ volatile ("hlt");
    }
}

void poweroff(void) {
    printk_level(LOGLEVEL_INFO, "Shutting down...\n");
    #ifdef CONFIG_ACPI
    if (acpi_poweroff() == 0) {
        return;
    }
    #endif
    
    panic("ACPI poweroff failed!\nPlease press the power button manually.");
}