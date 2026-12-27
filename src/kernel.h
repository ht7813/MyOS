// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <autoconf.h>

#ifndef NULL
#define NULL ((void *)0)
#endif

typedef struct {
  unsigned long long base;
  unsigned long long size;
  unsigned int type;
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
  GOPFrameBuffer fb;
  unsigned long long memmap_base;
  unsigned int memmap_size;
  unsigned int memmap_desc_size;
  unsigned long long rsdp;
  unsigned long long firmware_vendor;
  unsigned int firmware_revision;
  unsigned long long cmdline;
  unsigned long long boot_device;
  unsigned long long time_base;

  // 新增：内核加载信息
  unsigned long long kernel_base; // 内核加载基址
  unsigned long long kernel_size; // 内核大小
  // UEFI Runtime Services
  unsigned long long runtime_services;
  unsigned long long runtime_table_size;
} KernelBootInfo;

typedef void (*KERNEL_ENTRY)(KernelBootInfo *);

#ifdef __KERNEL__
const char *get_kernel_version(void);
typedef struct {
  int loglevel;
  int nowait;
  int nogui;
  int printk_timestamp;
} KernelConfig;
#ifdef CONFIG_GOP_SUPPORT
void draw_ui(KernelBootInfo *info);
#endif
#endif
