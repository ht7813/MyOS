// SPDX-License-Identifier: GPL-2.0-only
#include "core.h"

#ifndef __LOADER__
#error This is Loader Source, DO NOT Compile it directly. Use make instead.
#endif

#define IS_ELF(Ehdr) \
((Ehdr)->e_ident[EI_MAG0] == ELFMAG0 && \
(Ehdr)->e_ident[EI_MAG1] == ELFMAG1 && \
(Ehdr)->e_ident[EI_MAG2] == ELFMAG2 && \
(Ehdr)->e_ident[EI_MAG3] == ELFMAG3)

// loader/loader.c

void PrintGuid(CHAR16* prefix, EFI_GUID *guid) {
      if (!guid) {
        Print(L"%s(null GUID)\n", prefix);
        return;
    }
    Print(L"%s%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x\n", prefix, 
          guid->Data1,
          guid->Data2,
          guid->Data3,
          guid->Data4[0],
          guid->Data4[1],
          guid->Data4[2],
          guid->Data4[3],
          guid->Data4[4],
          guid->Data4[5],
          guid->Data4[6],
          guid->Data4[7]);
}

BOOLEAN
MyCompareGuid(
    IN CONST EFI_GUID *Guid1,
    IN CONST EFI_GUID *Guid2
)
{
    CONST UINT8 *g1 = (CONST UINT8 *)Guid1;
    CONST UINT8 *g2 = (CONST UINT8 *)Guid2;
    
    // 逐字节比较（最安全，但稍慢）
    for (int i = 0; i < 16; i++) {
        if (g1[i] != g2[i]) {
            return FALSE;
        }
    }
    return TRUE;
}

void *my_memcpy(void *dest, const void *src, size_t n) {
  unsigned char *d = (unsigned char *)dest;
  const unsigned char *s = (const unsigned char *)src;

  if (d == s || n == 0) return dest;

  // 检查重叠
  if (d > s && d < s + n) {
    d += n;
    s += n;
    while (n--) {
      *--d = *--s;
    }
    return dest;
  }

  // 8 字节对齐复制
  if (((uintptr_t)d & 7) == 0 && ((uintptr_t)s & 7) == 0) {
    uint64_t *d64 = (uint64_t *)d;
    const uint64_t *s64 = (const uint64_t *)s;
    while (n >= 8) {
      *d64++ = *s64++;
      n -= 8;
    }
    d = (unsigned char *)d64;
    s = (const unsigned char *)s64;
  }

  // 剩余字节
  while (n--) {
    *d++ = *s++;
  }

  return dest;
}

void *my_memset(void *s, int c, size_t n) {
  unsigned char *p = (unsigned char *)s;

  // 8 字节对齐
  if (((uintptr_t)p & 7) == 0 && n >= 8) {
    uint64_t *p64 = (uint64_t *)p;
    uint64_t val = (uint64_t)(unsigned char)c;
    val |= val << 8;
    val |= val << 16;
    val |= val << 32;
    while (n >= 8) {
      *p64++ = val;
      n -= 8;
    }
    p = (unsigned char *)p64;
  }

  while (n--) {
    *p++ = (unsigned char)c;
  }

  return s;
}

EFI_STATUS GetRSDP(EFI_SYSTEM_TABLE *SystemTable, UINT64 *rsdp) {
    EFI_GUID acpi_guid = ACPI_TABLE_GUID;
    EFI_GUID acpi2_guid = ACPI_20_TABLE_GUID;
    EFI_CONFIGURATION_TABLE *config = SystemTable->ConfigurationTable;
    UINTN num = SystemTable->NumberOfTableEntries;
    
    // 优先找 ACPI 2.0
    for (UINTN i = 0; i < num; i++) {
        if (MyCompareGuid(&config[i].VendorGuid, &acpi2_guid)) {
            *rsdp = (UINT64)config[i].VendorTable;
            Print(L"  Found ACPI 2.0 at 0x%llx\n", *rsdp);
            return EFI_SUCCESS;
        }
    }
    
    // 再找 ACPI 1.0（如果 2.0 不存在）
    for (UINTN i = 0; i < num; i++) {
        if (MyCompareGuid(&config[i].VendorGuid, &acpi_guid)) {
            *rsdp = (UINT64)config[i].VendorTable;
            Print(L"  Found ACPI 1.0 at 0x%llx\n", *rsdp);
            return EFI_SUCCESS;
        }
    }
    
    Print(L"ACPI not found\n");
    return EFI_NOT_FOUND;
}

EFI_STATUS LoadELF(VOID *KernelBuffer, UINTN FileSize,
                          EFI_PHYSICAL_ADDRESS *EntryPoint,
                          EFI_PHYSICAL_ADDRESS *LoadBase,
                          UINTN *LoadSize)
{
  Elf64_Ehdr *Ehdr = (Elf64_Ehdr *)KernelBuffer;
  Elf64_Phdr *Phdr;
  UINTN i;
  EFI_PHYSICAL_ADDRESS MinAddr = ~0ULL;
  EFI_PHYSICAL_ADDRESS MaxAddr = 0;
  //EFI_PHYSICAL_ADDRESS LoadAddr;
  EFI_STATUS Status;
  Print((CHAR16 *)L"\n=== ELF Header Debug ===\n");
  Print((CHAR16 *)L"e_ident: %c%c%c%c\n",
        Ehdr->e_ident[EI_MAG0], Ehdr->e_ident[EI_MAG1],
        Ehdr->e_ident[EI_MAG2], Ehdr->e_ident[EI_MAG3]);
  Print((CHAR16 *)L"e_type: %d (expected 2 for ET_EXEC)\n", Ehdr->e_type);
  Print((CHAR16 *)L"e_machine: %d (expected 62 for x86_64)\n", Ehdr->e_machine);
  Print((CHAR16 *)L"e_version: %d\n", Ehdr->e_version);
  Print((CHAR16 *)L"e_entry: 0x%llx\n", (unsigned long long)Ehdr->e_entry);
  Print((CHAR16 *)L"e_phoff: 0x%llx\n", (unsigned long long)Ehdr->e_phoff);
  Print((CHAR16 *)L"e_phnum: %d\n", Ehdr->e_phnum);
  Print((CHAR16 *)L"e_phentsize: %d\n", Ehdr->e_phentsize);
  Print((CHAR16 *)L"e_ehsize: %d\n", Ehdr->e_ehsize);
  Print((CHAR16 *)L"========================\n\n");

  if (FileSize < sizeof(Elf64_Ehdr)) {
    Print((CHAR16 *)L"Error: File too small for ELF header\n");
    return EFI_UNSUPPORTED;
  }

  if (!IS_ELF(Ehdr)) {
    Print((CHAR16 *)L"Error: Invalid ELF magic\n");
    return EFI_UNSUPPORTED;
  }

  if (Ehdr->e_ident[EI_CLASS] != ELFCLASS64) {
    Print((CHAR16 *)L"Error: Not a 64-bit ELF\n");
    return EFI_UNSUPPORTED;
  }

  if (Ehdr->e_type != ET_EXEC && Ehdr->e_type != ET_DYN) {
    Print((CHAR16 *)L"Error: Not an executable (type=%d)\n", Ehdr->e_type);
    return EFI_UNSUPPORTED;
  }

  if (Ehdr->e_phoff + Ehdr->e_phnum * Ehdr->e_phentsize > FileSize) {
    Print((CHAR16 *)L"Error: Program headers out of bounds\n");
    return EFI_UNSUPPORTED;
  }

  Phdr = (Elf64_Phdr *)((UINT8 *)KernelBuffer + Ehdr->e_phoff);
  for (i = 0; i < Ehdr->e_phnum; i++) {
    if (Phdr[i].p_type == PT_LOAD) {
      EFI_PHYSICAL_ADDRESS SegStart = Phdr[i].p_paddr;
      EFI_PHYSICAL_ADDRESS SegEnd = SegStart + Phdr[i].p_memsz;
      if (SegStart < MinAddr) MinAddr = SegStart;
      if (SegEnd > MaxAddr) MaxAddr = SegEnd;
    }
  }

  if (MinAddr == ~0ULL) {
    Print((CHAR16 *)L"Error: No loadable segments found\n");
    return EFI_UNSUPPORTED;
  }

  // 对齐到页边界
  MinAddr = MinAddr & ~(EFI_PHYSICAL_ADDRESS)0xFFF;
  MaxAddr = (MaxAddr + 0xFFF) & ~(EFI_PHYSICAL_ADDRESS)0xFFF;

  Print((CHAR16 *)L"ELF physical range: 0x%llx - 0x%llx (size: 0x%x)\n",
        (unsigned long long)MinAddr, (unsigned long long)MaxAddr,
        (UINTN)(MaxAddr - MinAddr));

  // 2. 确保物理地址可用（MapVirtToPhys 的 UEFI 等价）
  // 尝试分配这些物理地址
  UINTN PageCount = EFI_SIZE_TO_PAGES((UINTN)(MaxAddr - MinAddr));
  EFI_PHYSICAL_ADDRESS AllocAddr = MinAddr;

  Status = uefi_call_wrapper(BS->AllocatePages, 4,
                             AllocateAddress, EfiLoaderData,
                             PageCount, &AllocAddr);

  if (EFI_ERROR(Status)) {
    Print((CHAR16 *)L"Warning: Cannot use physical address 0x%llx, "
    L"will use allocated address\n", (unsigned long long)MinAddr);

    // 如果物理地址不可用，使用任意地址
    AllocAddr = 0;
    Status = uefi_call_wrapper(BS->AllocatePages, 4,
                               AllocateAnyPages, EfiLoaderData,
                               PageCount, &AllocAddr);
    if (EFI_ERROR(Status)) {
      Print((CHAR16 *)L"Error: AllocatePages failed! Status=%r\n", Status);
      return Status;
    }
    Print((CHAR16 *)L"Allocated at 0x%llx instead\n", (unsigned long long)AllocAddr);

    // 注意：如果地址变了，需要调整入口点
    *EntryPoint = Ehdr->e_entry + (AllocAddr - MinAddr);
  } else {
    *EntryPoint = Ehdr->e_entry;
  }

  *LoadBase = AllocAddr;
  *LoadSize = (UINTN)(MaxAddr - MinAddr);

  // 3. 清零目标内存
  Print((CHAR16 *)L"Zeroing memory at 0x%llx, size 0x%x\n",
        (unsigned long long)AllocAddr, (UINTN)(MaxAddr - MinAddr));

  // 使用自己的 memset（避免 GNU-EFI 的 bug）
  my_memset((VOID *)(UINTN)AllocAddr, 0, (UINTN)(MaxAddr - MinAddr));

  // 4. 复制各个段到它们应该在的位置
  Phdr = (Elf64_Phdr *)((UINT8 *)KernelBuffer + Ehdr->e_phoff);
  for (i = 0; i < Ehdr->e_phnum; i++) {
    if (Phdr[i].p_type == PT_LOAD) {
      // 计算目标地址：加载基址 + (段物理地址 - 最小物理地址)
      UINTN Offset = (UINTN)(Phdr[i].p_paddr - MinAddr);
      VOID *Dest = (VOID *)((UINTN)AllocAddr + Offset);
      VOID *Src = (VOID *)((UINTN)KernelBuffer + Phdr[i].p_offset);
      UINTN CopySize = (UINTN)Phdr[i].p_filesz;

      Print((CHAR16 *)L"Segment %d: paddr=0x%llx, dest=0x%p, src=0x%p, size=0x%x\n",
            i, (unsigned long long)Phdr[i].p_paddr, Dest, Src, CopySize);

      if (CopySize > 0) {
        // 使用自己的 memcpy
        my_memcpy(Dest, Src, CopySize);
      }
      // BSS 部分已经由上面的 memset 清零
    }
  }

  Print((CHAR16 *)L"=== Load Result ===\n");
  Print((CHAR16 *)L"EntryPoint: 0x%llx\n", (unsigned long long)*EntryPoint);
  Print((CHAR16 *)L"LoadBase: 0x%llx\n", (unsigned long long)*LoadBase);
  Print((CHAR16 *)L"LoadSize: 0x%x\n", (UINTN)*LoadSize);
  Print((CHAR16 *)L"==================\n");

  return EFI_SUCCESS;
}