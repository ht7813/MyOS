/* loader/loader.c - UEFI kernel loader using GNU-EFI */
// SPDX-License-Identifier: GPL-2.0-only
#include "core.h"
#include <autoconf.h>

#ifndef __LOADER__
#error This is Loader Source, DO NOT Compile it directly. Use make instead.
#endif

static KernelBootInfo BootInfo __attribute__((aligned(4096)));

static EFI_STATUS load_kernel(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable, CHAR16* cmdline) {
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
  UINT64 rsdp = 0;
  if (EFI_ERROR(GetRSDP(SystemTable, &rsdp))) {
      Print(L"ACPI not found, using 0\n");
  } else {
      Print(L"ACPI RSDP at 0x%llx\n", rsdp);
  }
  BootInfo.rsdp = rsdp;
  BootInfo.firmware_vendor = (unsigned long long)SystemTable->FirmwareVendor;
  BootInfo.firmware_revision = SystemTable->FirmwareRevision;
  BootInfo.cmdline = (unsigned long long)cmdline;
  BootInfo.boot_device = (unsigned long long)ImageHandle;
  BootInfo.kernel_base = LoadBase;
  BootInfo.kernel_size = LoadSize;

  /* 10. Exit Boot Services with retry */
  Print((CHAR16 *)L"Exiting Boot Services...\n");

  // !!! Here be drangons !!!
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

#if CONFIG_LOADER_INTERACTIVE || CONFIG_LOADER_HYBRID

// 等待任意键
static void wait_for_any_key(void) {
    EFI_INPUT_KEY key;
    while (1) {
        uefi_call_wrapper(ST->ConIn->ReadKeyStroke, 2, ST->ConIn, &key);
        if (key.UnicodeChar != 0 || key.ScanCode != 0) {
            return;
        }
    }
}

static CHAR16* show_boot_menu(void) {
    CHAR16 *choices[] = {
        L"1. Boot MyOS (Normal)",
        L"2. Boot MyOS (Debug)",
        L"3. Boot MyOS (Quiet)",
        L"4. Boot MyOS (No Wait Countdown)",
        L"5. Boot MyOS (No GUI)",
        L"6. Exit"
    };
    UINTN num_choices = sizeof(choices) / sizeof(choices[0]);
    EFI_INPUT_KEY key;
    CHAR16 input[4] = {0};
    UINTN index = 0;
    
    while (1) {
        // 清屏
        Print(L"\n");
        Print(L"========================================\n");
        Print(L"        MyOS Boot Loader v1.0\n");
        Print(L"========================================\n");
        for (UINTN i = 0; i < num_choices; i++) {
            Print(L"  %s\n", choices[i]);
        }
        Print(L"========================================\n");
        Print(L"Enter choice (1-%d): ", num_choices);
        
        // 等待输入
        index = 0;
        while (1) {
            uefi_call_wrapper(ST->ConIn->ReadKeyStroke, 2, ST->ConIn, &key);
            
            // 数字键 0-9
            if (key.UnicodeChar >= L'0' && key.UnicodeChar <= L'9') {
                Print(L"%c", key.UnicodeChar);
                input[index++] = key.UnicodeChar;
                input[index] = L'\0';
            }
            // 回车键（确认）
            else if (key.UnicodeChar == L'\r') {
                Print(L"\n");
                break;
            }
            // 退格键（删除）
            else if (key.UnicodeChar == L'\b' && index > 0) {
                Print(L"\b \b");
                index--;
                input[index] = L'\0';
            }
            // 超时或无效按键 → 重新显示菜单
            else {
                // 忽略无效按键
            }
        }
        
        // 解析输入
        if (index == 0) {
            // 直接回车 → 默认选择 1
            Print(L"Using default (Normal)\n");
            return L"normal";
        }
        
        UINTN choice = input[0] - L'0';
        
        // 检查选择是否有效
        if (choice >= 1 && choice <= num_choices) {
            switch (choice) {
                case 1: return L"normal";
                case 2: return L"debug";
                case 3: return L"quiet";
                case 4: return L"nowait";
                case 5: return L"nogui";
                case 6:
                    Print(L"Exiting...\n");
                    return NULL;
                default:
                    return L"normal";
            }
        } else {
            Print(L"Invalid choice: %d. Press any key to retry...\n", choice);
            wait_for_any_key();
            // 继续循环，重新显示菜单
        }
    }
}
#endif

// loader/loader.c

static CHAR16* skip_program_name(CHAR16 *cmdline) {
    if (!cmdline || *cmdline == '\0') {
        return cmdline;
    }
    
    // 检查是否包含空格
    BOOLEAN has_space = FALSE;
    for (CHAR16 *p = cmdline; *p; p++) {
        if (*p == L' ' || *p == L'\t') {
            has_space = TRUE;
            break;
        }
    }
    
    // 没有空格 → 可能是：
    // 1. "bootx64.efi"（只有程序名，没有参数）
    // 2. "debug"（只有参数，来自 GRUB）
    if (!has_space) {
        // 检查是否以 .efi 结尾（不区分大小写）
        size_t len = StrLen(cmdline);
        if (len > 4) {
            // 检查最后 4 个字符是否是 .efi
            CHAR16 *ext = cmdline + len - 4;
            if ((ext[0] == L'.' || ext[0] == L'.') &&
                (ext[1] == L'e' || ext[1] == L'E') &&
                (ext[2] == L'f' || ext[2] == L'F') &&
                (ext[3] == L'i' || ext[3] == L'I')) {
                // 以 .efi 结尾 → 是程序名，没有参数
                return cmdline + len;
            }
        }
        // 不以 .efi 结尾 → 是参数（来自 GRUB）
        return cmdline;
    }
    
    // 有空格 → 需要检查第一个 token 是否是程序名
    CHAR16 *first_token = cmdline;
    CHAR16 *p = cmdline;
    
    // 找到第一个空格
    while (*p && *p != L' ' && *p != L'\t') {
        p++;
    }
    
    // 检查第一个 token 是否以 .efi 结尾
    size_t token_len = p - first_token;
    if (token_len > 4) {
        CHAR16 *ext = first_token + token_len - 4;
        if ((ext[0] == L'.' || ext[0] == L'.') &&
            (ext[1] == L'e' || ext[1] == L'E') &&
            (ext[2] == L'f' || ext[2] == L'F') &&
            (ext[3] == L'i' || ext[3] == L'I')) {
            // 第一个 token 是程序名 → 跳过它
            // 跳过空格
            while (*p && (*p == L' ' || *p == L'\t')) {
                p++;
            }
            return p;
        }
    }
    
    // 第一个 token 不是程序名 → 可能是参数（来自 GRUB）
    return cmdline;
}


// 去除首尾空格
static void trim(CHAR16 *str) {
    if (!str || *str == '\0') return;
    
    // 去除开头空格
    CHAR16 *start = str;
    while (*start == L' ' || *start == L'\t') {
        start++;
    }
    
    // 如果全部是空格
    if (*start == '\0') {
        *str = '\0';
        return;
    }
    
    // 移到开头
    if (start != str) {
        CHAR16 *dst = str;
        while (*start) {
            *dst++ = *start++;
        }
        *dst = '\0';
    }
    
    // 去除结尾空格
    CHAR16 *end = str + StrLen(str) - 1;
    while (end > str && (*end == L' ' || *end == L'\t')) {
        *end = '\0';
        end--;
    }
}

static CHAR16* get_cmdline(EFI_HANDLE ImageHandle) {
    EFI_LOADED_IMAGE_PROTOCOL *LoadedImage = NULL;
    EFI_STATUS Status;
    static CHAR16 args_buffer[256];
    
    Status = uefi_call_wrapper(BS->HandleProtocol, 3,
                               ImageHandle,
                               &LoadedImageProtocol,
                               (VOID**)&LoadedImage);
    
    if (EFI_ERROR(Status) || !LoadedImage) {
        return L"";
    }
    
    if (LoadedImage->LoadOptionsSize > 0 && LoadedImage->LoadOptions) {
        CHAR16 *full = (CHAR16*)LoadedImage->LoadOptions;
        CHAR16 *args = skip_program_name(full);
        
        if (args && *args) {
            // 复制到静态缓冲区
            StrCpy(args_buffer, args);
            // 去除首尾空格
            trim(args_buffer);
            return args_buffer;
        }
    }
    
    return L"";
}

// 主入口
EFI_STATUS
EFIAPI
efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
    EFI_STATUS Status;
    CHAR16 *cmdline = NULL;
    
    // 1. 初始化
    InitializeLib(ImageHandle, SystemTable);
    Print(L"Hello from MyOS EFI Loader!\n");
    
    // 2. 获取外部传入的 cmdline（如果有）
    CHAR16 *external_cmdline = get_cmdline(ImageHandle);
    BOOLEAN has_external_cmdline = (StrLen(external_cmdline) > 0);
    
    if (has_external_cmdline) {
        Print(L"External cmdline: '%s'\n", external_cmdline);
    }
    
    // 3. 根据配置决定行为
#if CONFIG_LOADER_INTERACTIVE
    // ============ 纯交互模式 ============
    Print(L"Mode: Interactive (Menu)\n");
    cmdline = show_boot_menu();
    if (cmdline == NULL) {
        Print(L"User exited boot menu. Halting.\n");
        return EFI_ABORTED;
    }
    
#elif CONFIG_LOADER_HYBRID
    // ============ 混合模式 ============
    Print(L"Mode: Hybrid (Cmdline or Menu)\n");
    
    if (has_external_cmdline) {
        // 有外部参数 → 被动模式
        Print(L"Using external cmdline: '%s'\n", external_cmdline);
        cmdline = external_cmdline;
    } else {
        // 无外部参数 → 交互模式
        Print(L"No external cmdline found. Showing menu...\n");
        cmdline = show_boot_menu();
        if (cmdline == NULL) {
            Print(L"User exited boot menu. Halting.\n");
            return EFI_ABORTED;
        }
    }
    
#elif CONFIG_LOADER_PASSIVE
    // ============ 纯被动模式 ============
    Print(L"Mode: Passive (Accept cmdline)\n");
    
    if (has_external_cmdline) {
        cmdline = external_cmdline;
    } else {
        // 没有外部参数，使用默认
        Print(L"No external cmdline. Using default.\n");
        cmdline = L"normal";
    }
    Print(L"Using cmdline: '%s'\n", cmdline);
    
#else
    // ============ 未定义模式 ============
    #error "No loader mode defined! Set CONFIG_LOADER_INTERACTIVE, CONFIG_LOADER_HYBRID, or CONFIG_LOADER_PASSIVE"
#endif

    // 4. 加载内核
    Print(L"Loading kernel with cmdline: '%s'\n", cmdline);
    Status = load_kernel(ImageHandle, SystemTable, cmdline);
    
    if (EFI_ERROR(Status)) {
        Print(L"Failed to load kernel! Status=%r\n", Status);
        return Status;
    }
    
    // 5. 不应该到达这里（load_kernel 不会返回）
    Print(L"ERROR: load_kernel returned!\n");
    return EFI_ABORTED;
}