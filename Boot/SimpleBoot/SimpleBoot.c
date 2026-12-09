/*
 * SimpleBoot.c — 教学用极简 UEFI 引导入口
 *
 * 只做三件事：
 *   1. 拿到 GOP 帧缓冲信息
 *   2. 从本 EFI 所在卷读 Payload.elf / Kernel.elf 并按 PT_LOAD 装入
 *   3. ExitBootServices 后以 MS ABI（RCX）跳进入口，递上 SIMPLE_BOOT_CONFIG*
 *
 * 不做：串口、ACPI、xHCI、EDID 选模、BLOCKS.ID 认盘、MemoryMap 交给载荷。
 */
#include <Uefi.h>
#include <Library/UefiLib.h>

#include "SimpleBootPrivate.h"

EFI_STATUS EFIAPI UefiMain(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
    EFI_STATUS         Status;
    SIMPLE_BOOT_CONFIG BootConfig;

    (VOID)SystemTable;
    BootConfig.Video.FrameBufferBase      = 0;
    BootConfig.Video.FrameBufferSize      = 0;
    BootConfig.Video.HorizontalResolution = 0;
    BootConfig.Video.VerticalResolution   = 0;
    BootConfig.Video.PixelsPerScanLine    = 0;
    BootConfig.EntryAddress               = 0;

    Status = FillGraphicsOutput(ImageHandle, &BootConfig.Video);
    if (EFI_ERROR(Status)) {
        Print(L"SimpleBoot: FillGraphicsOutput failed: %r\n", Status);
        return Status;
    }

    Status = LoadElfPayload(ImageHandle, &BootConfig);
    if (EFI_ERROR(Status)) {
        Print(L"SimpleBoot: LoadElfPayload failed: %r\n", Status);
        return Status;
    }

    Print(L"SimpleBoot: Jump 0x%lx  FB=0x%lx %ux%u\n",
          BootConfig.EntryAddress,
          BootConfig.Video.FrameBufferBase,
          BootConfig.Video.HorizontalResolution,
          BootConfig.Video.VerticalResolution);

    return JumpToPayload(ImageHandle, &BootConfig);
}
