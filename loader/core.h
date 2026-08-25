// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <efi.h>
#include <efilib.h>
#include "elf64.h"
#include "kernel.h"

#ifndef __LOADER__
#error This is Loader Source, DO NOT Include to user program.
#endif

EFI_STATUS LoadELF(VOID *KernelBuffer, UINTN FileSize,
                          EFI_PHYSICAL_ADDRESS *EntryPoint,
                          EFI_PHYSICAL_ADDRESS *LoadBase,
                          UINTN *LoadSize);
EFI_STATUS GetRSDP(EFI_SYSTEM_TABLE *SystemTable, UINT64 *rsdp);