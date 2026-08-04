/* KernelLoader.c - UEFI application to load and jump to a custom kernel */
// SPDX-License-Identifier: GPL-2.0-only
#include <Uefi.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/BaseMemoryLib.h>
#include <Protocol/SimpleFileSystem.h>
#include <Guid/FileInfo.h>
#include "kernel.h"

static KernelBootInfo BootInfo __attribute__((aligned(4096)));

EFI_STATUS
EFIAPI
UefiMain (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
)
{
  EFI_STATUS              Status;
  EFI_FILE_IO_INTERFACE   *FileSystem;
  EFI_FILE_HANDLE         RootDir;
  EFI_FILE_HANDLE         KernelFile;
  EFI_FILE_INFO           *FileInfo;
  UINTN                   FileInfoSize;
  UINTN                   FileSize;
  VOID                    *KernelBuffer;
  //KERNEL_ENTRY            EntryPoint;
  UINTN                   MapKey, DescriptorSize, MapSize;
  UINT32                  DescriptorVersion;
  EFI_MEMORY_DESCRIPTOR   *MemoryMap;
  EFI_PHYSICAL_ADDRESS    RequestedAddress;
  UINTN                   Attempt;
  UINTN                   PageCount;

  Print(L"Hello from UEFI Kernel Loader!\n");

  /* 1. Locate the Simple File System protocol */
  Status = gBS->LocateProtocol(&gEfiSimpleFileSystemProtocolGuid, NULL, (VOID**)&FileSystem);
  if (EFI_ERROR(Status)) {
    Print(L"Error: No File System found!\n");
    return Status;
  }

  RootDir = NULL;
  Status = FileSystem->OpenVolume(FileSystem, &RootDir);
  if (EFI_ERROR(Status)) {
    Print(L"Error: Open Root Dir!\n");
    return Status;
  }

  /* 2. Open Kernel.bin */
  KernelFile = NULL;
  Status = RootDir->Open(RootDir, &KernelFile, L"kernel.bin", EFI_FILE_MODE_READ, 0);
  if (EFI_ERROR(Status)) {
    Print(L"Error: kernel.bin not found!\n");
    return Status;
  }

  /* 3. Get file size */
  FileInfo = NULL;
  FileInfoSize = 0;

  Status = KernelFile->GetInfo(KernelFile, &gEfiFileInfoGuid, &FileInfoSize, NULL);
  if (Status != EFI_BUFFER_TOO_SMALL) {
    Print(L"Error: GetInfo size failed!\n");
    return Status;
  }

  FileInfo = AllocatePool(FileInfoSize);
  if (!FileInfo) {
    Print(L"Error: AllocatePool for FileInfo failed!\n");
    return EFI_OUT_OF_RESOURCES;
  }

  Status = KernelFile->GetInfo(KernelFile, &gEfiFileInfoGuid, &FileInfoSize, FileInfo);
  if (EFI_ERROR(Status)) {
    Print(L"Error: GetInfo data failed!\n");
    FreePool(FileInfo);
    return Status;
  }

  FileSize = (UINTN)FileInfo->FileSize;
  Print(L"File size: %d bytes\n", FileSize);
  FreePool(FileInfo);

  /* 4. Allocate memory and load the kernel */
  PageCount = EFI_SIZE_TO_PAGES(FileSize);
  RequestedAddress = 0x100000;
  KernelBuffer = NULL;

  for (Attempt = 0; Attempt < 16; Attempt++) {
    Status = gBS->AllocatePages(AllocateAddress, EfiLoaderCode, PageCount, &RequestedAddress);
    if (!EFI_ERROR(Status)) {
      KernelBuffer = (VOID *)(UINTN)RequestedAddress;
      break;
    }

    RequestedAddress += 0x10000;
  }

  if (!KernelBuffer) {
    Print(L"Error: Allocate Memory!\n");
    return EFI_OUT_OF_RESOURCES;
  }

  Print(L"Kernel will be loaded at 0x%llx\n", (unsigned long long)RequestedAddress);

  Status = KernelFile->Read(KernelFile, &FileSize, KernelBuffer);
  if (EFI_ERROR(Status)) {
    Print(L"Error: Read File!\n");
    return Status;
  }

  Print(L"Kernel loaded at 0x%p, size: %d bytes\n", KernelBuffer, FileSize);
  Print(L"KernelBuffer = 0x%p\n", KernelBuffer);
  Print(L"First 8 bytes: 0x%016lx\n", *(unsigned long long*)KernelBuffer);

  /* 5. Close the file */
  KernelFile->Close(KernelFile);

  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  Status = gBS->LocateProtocol(&gEfiGraphicsOutputProtocolGuid, NULL, (VOID**)&Gop);
  if (!EFI_ERROR(Status) && Gop->Mode->Info) {
    BootInfo.fb.base = Gop->Mode->FrameBufferBase;
    BootInfo.fb.width = Gop->Mode->Info->HorizontalResolution;
    BootInfo.fb.height = Gop->Mode->Info->VerticalResolution;
    BootInfo.fb.pps = Gop->Mode->Info->PixelsPerScanLine;
    BootInfo.fb.bpp = 32;
    BootInfo.fb.pitch = BootInfo.fb.pps * 4;
  } else {
    Print(L"GOP not available, Status = %r\n", Status);
  }

  // ---------- 3. 填充其他信息 ----------
  BootInfo.rsdp = 0;  // TODO: 从 UEFI 配置表获取 ACPI RSDP
  BootInfo.firmware_vendor = (unsigned long long)L"EDK II";
  BootInfo.firmware_revision = 0x00010000;
  BootInfo.cmdline = (unsigned long long)L"test";
  BootInfo.boot_device = (unsigned long long)ImageHandle;

  /* 6. Prepare to exit Boot Services */
  Print(L"Exiting Boot Services...\n");

  /* 6a. Get the current memory map */
  MapSize = 0;
  MemoryMap = NULL;
  Status = gBS->GetMemoryMap(&MapSize, MemoryMap, &MapKey, &DescriptorSize, &DescriptorVersion);
  if (Status != EFI_BUFFER_TOO_SMALL) {
    Print(L"Error: GetMemoryMap size failed!\n");
    return Status;
  }

  MemoryMap = AllocatePool(MapSize);
  if (!MemoryMap) {
    Print(L"Error: AllocatePool for MemoryMap failed!\n");
    return EFI_OUT_OF_RESOURCES;
  }

  Status = gBS->GetMemoryMap(&MapSize, MemoryMap, &MapKey, &DescriptorSize, &DescriptorVersion);
  if (EFI_ERROR(Status)) {
    Print(L"Error: GetMemoryMap data failed!\n");
    FreePool(MemoryMap);
    return Status;
  }

  BootInfo.memmap_base = (unsigned long long)MemoryMap;
  BootInfo.memmap_size = MapSize / DescriptorSize;
  BootInfo.memmap_desc_size = DescriptorSize;
  CopyMem((VOID*)0x5000, &BootInfo, sizeof(KernelBootInfo));

  /* 6b. Exit Boot Services */
  Status = gBS->ExitBootServices(ImageHandle, MapKey);
  if (EFI_ERROR(Status)) {
    Print(L"Error: ExitBootServices failed! Trying again...\n");
    /* In case of failure, we need to get a fresh memory map and retry */
    FreePool(MemoryMap);
    MapSize = 0;
    MemoryMap = NULL;
    Status = gBS->GetMemoryMap(&MapSize, MemoryMap, &MapKey, &DescriptorSize, &DescriptorVersion);
    if (Status != EFI_BUFFER_TOO_SMALL) {
      Print(L"Error: GetMemoryMap size on retry failed!\n");
      return Status;
    }
    MemoryMap = AllocatePool(MapSize);
    if (!MemoryMap) {
      Print(L"Error: AllocatePool for MemoryMap on retry failed!\n");
      return EFI_OUT_OF_RESOURCES;
    }
    Status = gBS->GetMemoryMap(&MapSize, MemoryMap, &MapKey, &DescriptorSize, &DescriptorVersion);
    if (EFI_ERROR(Status)) {
      Print(L"Error: GetMemoryMap data on retry failed!\n");
      FreePool(MemoryMap);
      return Status;
    }
    Status = gBS->ExitBootServices(ImageHandle, MapKey);
    if (EFI_ERROR(Status)) {
      Print(L"Error: ExitBootServices retry failed!\n");
      FreePool(MemoryMap);
      return Status;
    }
  }
  __asm__ volatile (
    "cli\n"
    "movq %0, %%rdi\n"
    "jmp *%1\n"
    :
    : "r"((UINT64)0x5000), "r"(KernelBuffer)
    : "rdi"
  );

  /* Should never reach here */
  return EFI_SUCCESS;
}
