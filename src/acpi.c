// src/acpi.c
#include "acpi.h"
#include "printk.h"
#include "stdlib.h"
#include "io.h"

static RSDP *g_rsdp = NULL;
static FADT *g_fadt = NULL;

// ACPI 全局变量
uint16_t g_pm1a_cnt_blk = 0;
uint8_t g_s5_slp_typ = 0;
uint8_t g_reset_value = 0;
uint64_t g_reset_reg = 0;

static uint8_t checksum(void *ptr, size_t len) {
    uint8_t sum = 0;
    uint8_t *p = (uint8_t *)ptr;
    for (size_t i = 0; i < len; i++) {
        sum += p[i];
    }
    return sum;
}

static int acpi_parse_fadt(uint64_t addr) {
    g_fadt = (FADT *)addr;
    
    // 验证 checksum
    if (checksum(g_fadt, g_fadt->header.length) != 0) {
        printk_level(LOGLEVEL_DEBUG,"FADT checksum failed!\n");
        return -1;
    }
    
    printk_level(LOGLEVEL_DEBUG,"FADT found at 0x%llx\n", addr);
    printk_level(LOGLEVEL_DEBUG,"  OEM: %s\n", g_fadt->header.oemid);
    
    // 读取 PM1A_CNT_BLK（使用 64 位版本优先）
    if (g_fadt->X_PM1aControlBlock.Address && g_fadt->X_PM1aControlBlock.Address < 0xFFFF) {
        g_pm1a_cnt_blk = g_fadt->X_PM1aControlBlock.Address;
    } else {
        g_pm1a_cnt_blk = g_fadt->PM1aControlBlock;
    }

    if (!g_pm1a_cnt_blk) {
        printk_level(LOGLEVEL_WARNING, "PM1aControlBlock invalid, trying PM1b...\n");
        g_pm1a_cnt_blk = (g_fadt->X_PM1bControlBlock.Address && g_fadt->X_PM1bControlBlock.Address < 0xFFFF) ? g_fadt->X_PM1bControlBlock.Address : g_fadt->PM1bControlBlock;
    }
    
    printk_level(LOGLEVEL_DEBUG,"  PM1A_CNT_BLK: 0x%llx\n", g_pm1a_cnt_blk);

    if (!(g_fadt->Flags & (1 << 10))) {
        printk_level(LOGLEVEL_DEBUG, "  Reset Register: (not supported)\n");
    } else if (g_fadt->ResetReg.Address) {
        g_reset_reg = g_fadt->ResetReg.Address;
        g_reset_value = g_fadt->ResetValue;
        printk_level(LOGLEVEL_DEBUG,"  Reset Register: 0x%llx, value: 0x%x\n", 
               g_reset_reg, g_reset_value);
    }
    
    // 读取 SLP_TYP（从 DSDT 获取，但暂时硬编码）
    // 大多数系统 S5 的 SLP_TYP 是 0x00 或 0x01
    g_s5_slp_typ = 0x00;
    
    return 0;
}

static int acpi_parse_xsdt(uint64_t addr) {
    XSDT *xsdt = (XSDT *)addr;
    int count = (xsdt->header.length - sizeof(ACPI_TABLE_HEADER)) / 8;
    
    printk_level(LOGLEVEL_DEBUG,"XSDT: %d entries\n", count);
    
    for (int i = 0; i < count; i++) {
        uint64_t table_addr = xsdt->tables[i];
        ACPI_TABLE_HEADER *header = (ACPI_TABLE_HEADER *)table_addr;
        
        // 查找 FADT
        if (strncmp(header->signature, "FACP", 4) == 0) {
            return acpi_parse_fadt(table_addr);
        }
    }
    
    printk_level(LOGLEVEL_ERR,"FADT not found in XSDT\n");
    return -1;
}

int acpi_init(uint64_t rsdp_addr) {
    printk_level(LOGLEVEL_INFO, "Initializing ACPI...");
    if (!rsdp_addr) {
        printk_level(LOGLEVEL_ERR,"ACPI not available\n");
        return -1;
    }
    
    g_rsdp = (RSDP *)rsdp_addr;
    printk_level(LOGLEVEL_DEBUG,"RSDP at 0x%llx\n", rsdp_addr);
    printk_level(LOGLEVEL_DEBUG,"  OEM: %s\n", g_rsdp->oemid);
    printk_level(LOGLEVEL_DEBUG,"  Revision: %d\n", g_rsdp->revision);
    
    if (g_rsdp->revision >= 2 && g_rsdp->xsdt_address) {
        return acpi_parse_xsdt(g_rsdp->xsdt_address);
    } else {
        printk_level(LOGLEVEL_ERR,"ACPI 1.0 not supported (need XSDT)\n");
        return -1;
    }
    printk_level(LOGLEVEL_INFO, "ACPI Initialized");
}

// src/acpi.c

// src/acpi.c

int acpi_reboot(void) {
    if (!g_fadt) {
        printk_level(LOGLEVEL_ERR, "ACPI FADT not available\n");
        return -1;
    }
    
    // 1. 检查是否支持 Reset Register
    // FADT 版本 >= 2（你已经有 revision 了）
    // 检查 Flags 的 bit 10（ACPI 2.0+）
    if (!(g_fadt->Flags & (1 << 10))) {
        printk_level(LOGLEVEL_ERR, "ACPI Reset Register not supported (Flags bit 10=0)\n");
        return -1;
    }
    
    uint8_t space_id = g_fadt->ResetReg.AddressSpace;
    uint64_t address = g_fadt->ResetReg.Address;
    uint8_t reset_val = g_fadt->ResetValue;
    
    printk_level(LOGLEVEL_DEBUG, "ACPI Reset: space=0x%x, addr=0x%llx, val=0x%x\n",
                 space_id, address, reset_val);
    
    switch (space_id) {
        case 0x01:  // System I/O
            printk_level(LOGLEVEL_INFO, "ACPI Reset via I/O port 0x%llx\n", address);
            outb((uint16_t)address, reset_val);
            break;
            
        case 0x00:  // System Memory
            printk_level(LOGLEVEL_WARNING, "ACPI Reset via MMIO (0x%llx) - stub\n", address);
            return -1;
            
        case 0x02:  // PCI Configuration Space
            printk_level(LOGLEVEL_WARNING, "ACPI Reset via PCI Config Space - stub\n");
            return -1;
            
        default:
            printk_level(LOGLEVEL_ERR, "ACPI Reset: unsupported AddressSpaceId 0x%x\n", space_id);
            return -1;
    }
    
    // 如果成功，不会执行到这里
    return -1;
}

int acpi_poweroff(void) {
    if (!g_pm1a_cnt_blk) {
        printk_level(LOGLEVEL_ERR, "PM1A_CNT_BLK not available\n");
        return -1;
    }
    
    // 常见 SLP_TYP 值
    uint16_t s5_values[] = {0x2000, 0x2001, 0x0000, 0x0001};
    uint8_t slp_typs[] = {0x00, 0x01}; // Most of systems uses these two, but my fucking real hardware uses 0x07, Will add AML Parsing (Code lines ~= JVM)
    
    printk_level(LOGLEVEL_DEBUG, "ACPI Poweroff: PM1A_CNT_BLK=0x%llx\n", g_pm1a_cnt_blk);
    
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 2; j++) {
            uint16_t val = s5_values[i] | (slp_typs[j] << 10);
            printk_level(LOGLEVEL_DEBUG, "Trying value: 0x%x\n", val);
            outw(g_pm1a_cnt_blk, val);
            // 如果成功，系统会断电
            // 不会执行到这里
            sleep(100);
        }
    }
    
    printk_level(LOGLEVEL_ERR, "ACPI Poweroff failed\n");
    return -1;
}