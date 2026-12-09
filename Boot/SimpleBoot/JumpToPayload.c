/*
 * JumpToPayload.c — ExitBootServices 后跳进 ELF 入口
 *
 * UEFI/MS ABI：首参在 RCX。调用：Entry(BootConfig)。
 *
 * 下方 GetMemoryMap 循环是「教学可忽略的样板」：UEFI 规定 ExitBootServices
 * 必须带 MapKey，因此不得不先 GetMemoryMap；本教学路径不把 MemoryMap 交给载荷。
 */
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/BaseLib.h>

#include "SimpleBootPrivate.h"

typedef VOID (*PAYLOAD_ENTRY_FUNCTION)(SIMPLE_BOOT_CONFIG *);

EFI_STATUS JumpToPayload(EFI_HANDLE ImageHandle, SIMPLE_BOOT_CONFIG *BootConfig) {
    EFI_STATUS Status;
    UINTN      MapSize = 0;
    UINTN      MapKey = 0;
    UINTN      DescriptorSize = 0;
    UINT32     DescriptorVersion = 0;
    VOID      *MapBuffer = NULL;
    UINTN      Tries;
    UINTN      Needed;

    /* —— 教学可忽略的样板：仅为拿到 MapKey —— */
    Status = gBS->GetMemoryMap(&MapSize, NULL, &MapKey, &DescriptorSize,
                               &DescriptorVersion);
    if (Status != EFI_BUFFER_TOO_SMALL) {
        return Status;
    }
    MapSize += DescriptorSize * 16;
    Status = gBS->AllocatePool(EfiLoaderData, MapSize, &MapBuffer);
    if (EFI_ERROR(Status)) {
        return Status;
    }

    for (Tries = 0; Tries < 8; Tries++) {
        PAYLOAD_ENTRY_FUNCTION Entry;

        Needed = MapSize;
        Status = gBS->GetMemoryMap(&Needed, (EFI_MEMORY_DESCRIPTOR *)MapBuffer,
                                   &MapKey, &DescriptorSize, &DescriptorVersion);
        if (Status == EFI_BUFFER_TOO_SMALL) {
            gBS->FreePool(MapBuffer);
            MapSize = Needed + DescriptorSize * 16;
            Status = gBS->AllocatePool(EfiLoaderData, MapSize, &MapBuffer);
            if (EFI_ERROR(Status)) {
                return Status;
            }
            continue;
        }
        if (EFI_ERROR(Status)) {
            gBS->FreePool(MapBuffer);
            return Status;
        }

        Status = gBS->ExitBootServices(ImageHandle, MapKey);
        if (EFI_ERROR(Status)) {
            continue;
        }

        /*
         * BootConfig 在 UefiMain 栈上。极简载荷不换栈、画完就 hlt，栈仍有效。
         * 真内核若立刻换栈，须先把结构体拷走（见 BootPkg 的 PR-15 契约）。
         */
        Entry = (PAYLOAD_ENTRY_FUNCTION)(UINTN)BootConfig->EntryAddress;
        Entry(BootConfig);

        DisableInterrupts();
        CpuDeadLoop();
    }

    gBS->FreePool(MapBuffer);
    return Status;
}
