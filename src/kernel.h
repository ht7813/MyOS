// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#ifndef NULL
#define NULL ((void *)0)
#endif
typedef struct {
    unsigned long long base;
    unsigned long long size;
    unsigned int type;      // 1 = 可用, 2 = 保留, 3 = ACPI, 4 = NVS, 5 = 坏内存
    unsigned int reserved;
} MemoryMapEntry;

typedef struct {
    unsigned long long base;
    unsigned int width;
    unsigned int height;
    unsigned int pps;
    unsigned int bpp;
    unsigned int pitch;
} GOPFrameBuffer;

typedef struct {
    // 帧缓冲区
    GOPFrameBuffer fb;

    // 内存映射
    unsigned long long memmap_base;    // 内存映射数组的物理地址
    unsigned int memmap_size;          // 条目数量
    unsigned int memmap_desc_size;     // 每个条目的大小

    // ACPI
    unsigned long long rsdp;           // ACPI RSDP 地址

    // 固件信息
    unsigned long long firmware_vendor; // 固件厂商字符串地址
    unsigned int firmware_revision;     // 固件版本号

    // 命令行参数（可选）
    unsigned long long cmdline;         // 命令行字符串地址

    // 启动设备
    unsigned long long boot_device;     // 启动设备句柄

    // 时间
    unsigned long long time_base;       // 固件时间基准
} KernelBootInfo;
