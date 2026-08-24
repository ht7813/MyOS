/* loader/loader.c - UEFI kernel loader using GNU-EFI */
// SPDX-License-Identifier: GPL-2.0-only
#include <efi.h>
#include <efilib.h>
#include "elf64.h"
#include "kernel.h"

// 在 loader.c 开头添加
static void *my_memcpy(void *dest, const void *src, size_t n) {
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

static void *my_memset(void *s, int c, size_t n) {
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

static KernelBootInfo BootInfo __attribute__((aligned(4096)));

static EFI_STATUS LoadELF(VOID *KernelBuffer, UINTN FileSize,
                          EFI_PHYSICAL_ADDRESS *EntryPoint,
                          EFI_PHYSICAL_ADDRESS *LoadBase,
                          UINTN *LoadSize);

#define IS_ELF(Ehdr) \
((Ehdr)->e_ident[EI_MAG0] == ELFMAG0 && \
(Ehdr)->e_ident[EI_MAG1] == ELFMAG1 && \
(Ehdr)->e_ident[EI_MAG2] == ELFMAG2 && \
(Ehdr)->e_ident[EI_MAG3] == ELFMAG3)

EFI_STATUS
EFIAPI
efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
  EFI_STATUS Status;
  EFI_FILE_IO_INTERFACE *FileSystem;
  EFI_FILE_HANDLE RootDir;
  EFI_FILE_HANDLE KernelFile;
  EFI_FILE_INFO *FileInfo;
  UINTN FileInfoSize;
  UINTN FileSize;
  VOID *KernelBuffer;
  EFI_PHYSICAL_ADDRESS EntryPoint;
  EFI_PHYSICAL_ADDRESS LoadBase;
  UINTN LoadSize;
  UINTN MapKey, DescriptorSize, MapSize;
  UINT32 DescriptorVersion;
  EFI_MEMORY_DESCRIPTOR *MemoryMap;
  UINTN RetryCount = 0;
  const UINTN MAX_RETRIES = 3;

  InitializeLib(ImageHandle, SystemTable);

  Print((CHAR16 *)L"Hello from UEFI Kernel Loader (GNU-EFI)!\n");

  /* 1. Locate Simple File System */
  Status = uefi_call_wrapper(BS->LocateProtocol, 3,
                             &FileSystemProtocol, NULL,
                             (VOID**)&FileSystem);
  if (EFI_ERROR(Status)) {
    Print((CHAR16 *)L"Error: No File System found! Status=%r\n", Status);
    return Status;
  }

  /* 2. Open volume */
  Status = uefi_call_wrapper(FileSystem->OpenVolume, 2, FileSystem, &RootDir);
  if (EFI_ERROR(Status)) {
    Print((CHAR16 *)L"Error: Open Root Dir! Status=%r\n", Status);
    return Status;
  }

  /* 3. Open kernel.elf */
  Status = uefi_call_wrapper(RootDir->Open, 5, RootDir, &KernelFile,
                             (CHAR16 *)L"kernel.elf", EFI_FILE_MODE_READ, 0);
  if (EFI_ERROR(Status)) {
    Print((CHAR16 *)L"Error: kernel.elf not found! Status=%r\n", Status);
    return Status;
  }

  /* 4. Get file info */
  FileInfo = NULL;
  FileInfoSize = 0;
  Status = uefi_call_wrapper(KernelFile->GetInfo, 4, KernelFile,
                             &GenericFileInfo, &FileInfoSize, NULL);
  if (Status != EFI_BUFFER_TOO_SMALL) {
    Print((CHAR16 *)L"Error: GetInfo size failed! Status=%r\n", Status);
    return Status;
  }

  FileInfo = AllocatePool(FileInfoSize);
  if (!FileInfo) {
    Print((CHAR16 *)L"Error: AllocatePool failed!\n");
    return EFI_OUT_OF_RESOURCES;
  }

  Status = uefi_call_wrapper(KernelFile->GetInfo, 4, KernelFile,
                             &GenericFileInfo, &FileInfoSize, FileInfo);
  if (EFI_ERROR(Status)) {
    Print((CHAR16 *)L"Error: GetInfo data failed! Status=%r\n", Status);
    FreePool(FileInfo);
    return Status;
  }

  FileSize = (UINTN)FileInfo->FileSize;
  Print((CHAR16 *)L"File size: %d bytes\n", FileSize);
  FreePool(FileInfo);

  /* 5. Read entire ELF file */
  KernelBuffer = AllocatePool(FileSize);
  if (!KernelBuffer) {
    Print((CHAR16 *)L"Error: AllocatePool for kernel failed!\n");
    return EFI_OUT_OF_RESOURCES;
  }

  Status = uefi_call_wrapper(KernelFile->Read, 3, KernelFile, &FileSize, KernelBuffer);
  if (EFI_ERROR(Status)) {
    Print((CHAR16 *)L"Error: Read File! Status=%r\n", Status);
    FreePool(KernelBuffer);
    return Status;
  }

  Print((CHAR16 *)L"Kernel ELF loaded at 0x%p, size: %d bytes\n", KernelBuffer, FileSize);

  /* 6. Close file */
  uefi_call_wrapper(KernelFile->Close, 1, KernelFile);

  /* 7. Load ELF */
  Status = LoadELF(KernelBuffer, FileSize, &EntryPoint, &LoadBase, &LoadSize);
  if (EFI_ERROR(Status)) {
    Print((CHAR16 *)L"Error: Failed to load ELF! Status=%r\n", Status);
    FreePool(KernelBuffer);
    return Status;
  }

  Print((CHAR16 *)L"ELF loaded at 0x%llx, size: 0x%x, entry: 0x%llx\n",
        (unsigned long long)LoadBase, LoadSize,
        (unsigned long long)EntryPoint);

  FreePool(KernelBuffer);

  /* 8. Get GOP info */
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  Status = uefi_call_wrapper(BS->LocateProtocol, 3,
                             &GraphicsOutputProtocol, NULL, (VOID**)&Gop);
  if (!EFI_ERROR(Status) && Gop->Mode->Info) {
    BootInfo.fb.base = Gop->Mode->FrameBufferBase;
    BootInfo.fb.width = Gop->Mode->Info->HorizontalResolution;
    BootInfo.fb.height = Gop->Mode->Info->VerticalResolution;
    BootInfo.fb.pps = Gop->Mode->Info->PixelsPerScanLine;
    BootInfo.fb.bpp = 32;
    BootInfo.fb.pitch = BootInfo.fb.pps * 4;
    Print((CHAR16 *)L"GOP: %dx%d at 0x%llx\n",
          BootInfo.fb.width, BootInfo.fb.height,
          (unsigned long long)BootInfo.fb.base);
  } else {
    Print((CHAR16 *)L"GOP not available, Status = %r\n", Status);
    BootInfo.fb.base = 0xFD000000;
    BootInfo.fb.width = 1024;
    BootInfo.fb.height = 768;
    BootInfo.fb.pps = 1024;
    BootInfo.fb.bpp = 32;
    BootInfo.fb.pitch = 1024 * 4;
  }

  /* 9. Fill boot info */
  BootInfo.rsdp = 0;
  BootInfo.firmware_vendor = (unsigned long long)SystemTable->FirmwareVendor;
  BootInfo.firmware_revision = SystemTable->FirmwareRevision;
  BootInfo.cmdline = (unsigned long long)(CHAR16 *)L"test";
  BootInfo.boot_device = (unsigned long long)ImageHandle;
  BootInfo.kernel_base = LoadBase;
  BootInfo.kernel_size = LoadSize;

  /* 10. Exit Boot Services with retry */
  Print((CHAR16 *)L"Exiting Boot Services...\n");

  do {
    // 获取内存映射
    MapSize = 0;
    MemoryMap = NULL;
    Status = uefi_call_wrapper(BS->GetMemoryMap, 5, &MapSize, MemoryMap,
                               &MapKey, &DescriptorSize, &DescriptorVersion);
    if (Status != EFI_BUFFER_TOO_SMALL) {
      Print((CHAR16 *)L"Error: GetMemoryMap size failed! Status=%r\n", Status);
      return Status;
    }
    UINTN ActualSize = MapSize + 512;
    if (MemoryMap) FreePool(MemoryMap);
    MemoryMap = AllocatePool(ActualSize);
    if (!MemoryMap) {
      Print((CHAR16 *)L"Error: AllocatePool for MemoryMap failed!\n");
      return EFI_OUT_OF_RESOURCES;
    }

    Status = uefi_call_wrapper(BS->GetMemoryMap, 5, &ActualSize, MemoryMap,
                               &MapKey, &DescriptorSize, &DescriptorVersion);
    if (EFI_ERROR(Status)) {
      if (Status == EFI_BUFFER_TOO_SMALL) {
	      Print((CHAR16 *)L"Too small. Retry...");
	      continue;
      }
      Print((CHAR16 *)L"Error: GetMemoryMap data failed! Status=%r\n", Status);
      FreePool(MemoryMap);
      return Status;
    }
    MapSize = ActualSize;

    // 保存内存映射信息到 BootInfo（在 ExitBootServices 之前）
    BootInfo.memmap_base = (unsigned long long)MemoryMap;
    BootInfo.memmap_size = MapSize / DescriptorSize;
    BootInfo.memmap_desc_size = DescriptorSize;

    // 复制 BootInfo 到固定地址
    //CopyMem((VOID*)0x5000, &BootInfo, sizeof(KernelBootInfo));

    // 尝试退出 Boot Services
    Status = uefi_call_wrapper(BS->ExitBootServices, 2, ImageHandle, MapKey);

    if (EFI_ERROR(Status)) {
      RetryCount++;
      Print((CHAR16 *)L"Warning: ExitBootServices failed (retry %d/%d)! Status=%r\n",
            RetryCount, MAX_RETRIES, Status);
      FreePool(MemoryMap);

      if (RetryCount >= MAX_RETRIES) {
        Print((CHAR16 *)L"Error: Max retries exceeded!\n");
        return Status;
      }

      // 延迟一下再重试
      uefi_call_wrapper(BS->Stall, 1, 100000);  // 100ms
    }
  } while (EFI_ERROR(Status) && RetryCount < MAX_RETRIES);

  // 检查是否成功
  if (EFI_ERROR(Status)) {
    Print((CHAR16 *)L"Error: Failed to exit boot services!\n");
    return Status;
  }

  //Print((CHAR16 *)L"Boot Services exited successfully!\n");

  /* 11. Jump to kernel */
  KERNEL_ENTRY Entry = (KERNEL_ENTRY)(UINTN)EntryPoint;
  __asm__ volatile ("cli" : : : "memory");
  Entry(&BootInfo);  // 传递 &BootInfo
  return EFI_SUCCESS;
}

static EFI_STATUS LoadELF(VOID *KernelBuffer, UINTN FileSize,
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
