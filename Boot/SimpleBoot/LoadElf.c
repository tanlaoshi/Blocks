/*
 * LoadElf.c — 从本 EFI 所在卷读 Payload.elf / Kernel.elf，按 PT_LOAD 装入
 *
 * 相对 BootPkg/LoadKernel：不认 BLOCKS.ID / ROOT.CFG，只看启动卷上的固定路径。
 */
#include <Guid/FileInfo.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/BaseMemoryLib.h>

#include "SimpleBootPrivate.h"

#define ELF_MAGIC_LITTLE_ENDIAN 0x464C457FU
#define ELF_CLASS_64            2
#define ELF_MACHINE_X86_64      0x3E
#define ELF_PROGRAM_TYPE_LOAD   1
#define ELF_MAX_LOAD_SEGMENTS   8

#pragma pack(1)
typedef struct {
    UINT32 Magic;
    UINT8  Class;
    UINT8  Data;
    UINT8  Version;
    UINT8  OperatingSystemAbi;
    UINT8  AbiVersion;
    UINT8  Padding[7];
    UINT16 Type;
    UINT16 Machine;
    UINT32 Version32;
    UINT64 Entry;
    UINT64 ProgramHeaderOffset;
    UINT64 SectionHeaderOffset;
    UINT32 Flags;
    UINT16 HeaderSize;
    UINT16 ProgramHeaderSize;
    UINT16 ProgramHeaderCount;
    UINT16 SectionHeaderSize;
    UINT16 SectionHeaderCount;
    UINT16 SectionNameIndex;
} ELF64_FILE_HEADER;

typedef struct {
    UINT32 Type;
    UINT32 Flags;
    UINT64 Offset;
    UINT64 VirtualAddress;
    UINT64 PhysicalAddress;
    UINT64 SizeInFile;
    UINT64 SizeInMemory;
    UINT64 Align;
} ELF64_PROGRAM_HEADER;
#pragma pack()

STATIC EFI_STATUS ReadWholeFileFromRoot(EFI_FILE_PROTOCOL *Root,
                                        CONST CHAR16 *Path,
                                        EFI_PHYSICAL_ADDRESS *OutBuffer,
                                        UINTN *OutSize) {
    EFI_STATUS         Status;
    EFI_FILE_PROTOCOL *File = NULL;
    EFI_FILE_INFO     *FileInfo = NULL;
    UINTN              InfoSize;
    UINTN              Total;
    UINTN              Got;
    UINTN              PageCount;
    EFI_PHYSICAL_ADDRESS Buffer = 0;

    Status = Root->Open(Root, &File, (CHAR16 *)(UINTN)Path, EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(Status) || File == NULL) {
        return EFI_NOT_FOUND;
    }

    InfoSize = sizeof(EFI_FILE_INFO) + 128;
    Status = gBS->AllocatePool(EfiLoaderData, InfoSize, (VOID **)&FileInfo);
    if (EFI_ERROR(Status)) {
        File->Close(File);
        return Status;
    }
    Status = File->GetInfo(File, &gEfiFileInfoGuid, &InfoSize, FileInfo);
    if (Status == EFI_BUFFER_TOO_SMALL) {
        gBS->FreePool(FileInfo);
        Status = gBS->AllocatePool(EfiLoaderData, InfoSize, (VOID **)&FileInfo);
        if (!EFI_ERROR(Status)) {
            Status = File->GetInfo(File, &gEfiFileInfoGuid, &InfoSize, FileInfo);
        }
    }
    if (EFI_ERROR(Status)) {
        if (FileInfo != NULL) {
            gBS->FreePool(FileInfo);
        }
        File->Close(File);
        return Status;
    }

    Total = (UINTN)FileInfo->FileSize;
    gBS->FreePool(FileInfo);
    if (Total == 0) {
        File->Close(File);
        return EFI_NOT_FOUND;
    }

    PageCount = (Total >> 12) + 1;
    Status = gBS->AllocatePages(AllocateAnyPages, EfiLoaderData, PageCount, &Buffer);
    if (EFI_ERROR(Status)) {
        File->Close(File);
        return Status;
    }

    Got = 0;
    while (Got < Total) {
        UINTN Chunk = Total - Got;

        Status = File->Read(File, &Chunk, (VOID *)(UINTN)(Buffer + Got));
        if (EFI_ERROR(Status) || Chunk == 0) {
            break;
        }
        Got += Chunk;
    }
    File->Close(File);
    if (Got != Total) {
        gBS->FreePages(Buffer, PageCount);
        return EFI_VOLUME_CORRUPTED;
    }

    *OutBuffer = Buffer;
    *OutSize = Got;
    return EFI_SUCCESS;
}

STATIC EFI_STATUS ReadPayloadFromBootVolume(EFI_HANDLE ImageHandle,
                                            EFI_PHYSICAL_ADDRESS *OutBuffer,
                                            UINTN *OutSize) {
    STATIC CHAR16 *Paths[] = {
        L"\\Payload.elf",
        L"\\PAYLOAD.ELF",
        L"\\Kernel.elf",
        L"\\KERNEL.ELF",
    };
    EFI_STATUS                         Status;
    EFI_LOADED_IMAGE_PROTOCOL         *LoadedImage = NULL;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL   *FileSystem = NULL;
    EFI_FILE_PROTOCOL                 *Root = NULL;
    UINTN                              PathIndex;

    Status = gBS->HandleProtocol(ImageHandle, &gEfiLoadedImageProtocolGuid,
                                 (VOID **)&LoadedImage);
    if (EFI_ERROR(Status) || LoadedImage == NULL || LoadedImage->DeviceHandle == NULL) {
        return EFI_NOT_FOUND;
    }

    Status = gBS->HandleProtocol(LoadedImage->DeviceHandle,
                                 &gEfiSimpleFileSystemProtocolGuid,
                                 (VOID **)&FileSystem);
    if (EFI_ERROR(Status) || FileSystem == NULL) {
        return EFI_NOT_FOUND;
    }

    Status = FileSystem->OpenVolume(FileSystem, &Root);
    if (EFI_ERROR(Status) || Root == NULL) {
        return Status;
    }

    for (PathIndex = 0; PathIndex < sizeof(Paths) / sizeof(Paths[0]); PathIndex++) {
        Status = ReadWholeFileFromRoot(Root, Paths[PathIndex], OutBuffer, OutSize);
        if (!EFI_ERROR(Status)) {
            Root->Close(Root);
            return EFI_SUCCESS;
        }
    }
    Root->Close(Root);
    return EFI_NOT_FOUND;
}

STATIC EFI_STATUS LoadProgramHeaders(EFI_PHYSICAL_ADDRESS ElfBuffer, UINTN FileSize,
                                     UINT64 *OutEntry) {
    ELF64_FILE_HEADER    *FileHeader;
    ELF64_PROGRAM_HEADER *ProgramHeaders;
    UINTN                 HeaderIndex;
    UINT64                ProgramHeaderEnd;

    if (FileSize < sizeof(ELF64_FILE_HEADER)) {
        return EFI_UNSUPPORTED;
    }
    FileHeader = (ELF64_FILE_HEADER *)(UINTN)ElfBuffer;
    if (FileHeader->Magic != ELF_MAGIC_LITTLE_ENDIAN || FileHeader->Class != ELF_CLASS_64) {
        return EFI_UNSUPPORTED;
    }
    if (FileHeader->Machine != ELF_MACHINE_X86_64) {
        return EFI_UNSUPPORTED;
    }
    if (FileHeader->ProgramHeaderSize < sizeof(ELF64_PROGRAM_HEADER) ||
        FileHeader->ProgramHeaderCount == 0) {
        return EFI_UNSUPPORTED;
    }
    if (FileHeader->ProgramHeaderOffset >= FileSize) {
        return EFI_UNSUPPORTED;
    }
    ProgramHeaderEnd = FileHeader->ProgramHeaderOffset +
                       (UINT64)FileHeader->ProgramHeaderCount *
                       (UINT64)FileHeader->ProgramHeaderSize;
    if (ProgramHeaderEnd > FileSize) {
        return EFI_UNSUPPORTED;
    }

    ProgramHeaders = (ELF64_PROGRAM_HEADER *)(UINTN)(ElfBuffer +
                                                     FileHeader->ProgramHeaderOffset);
    for (HeaderIndex = 0; HeaderIndex < FileHeader->ProgramHeaderCount; HeaderIndex++) {
        ELF64_PROGRAM_HEADER *ProgramHeader =
            (ELF64_PROGRAM_HEADER *)((UINT8 *)ProgramHeaders +
                                     HeaderIndex * FileHeader->ProgramHeaderSize);
        EFI_PHYSICAL_ADDRESS SegmentBase;
        UINTN                SegmentPages;
        EFI_STATUS           Status;

        if (ProgramHeader->Type != ELF_PROGRAM_TYPE_LOAD ||
            ProgramHeader->SizeInMemory == 0) {
            continue;
        }
        if (ProgramHeader->Offset >= FileSize ||
            ProgramHeader->SizeInFile > FileSize - ProgramHeader->Offset) {
            return EFI_UNSUPPORTED;
        }

        SegmentPages = (UINTN)((ProgramHeader->SizeInMemory + 0xFFFULL) >> 12);
        SegmentBase = ProgramHeader->PhysicalAddress;
        Status = gBS->AllocatePages(AllocateAddress, EfiLoaderCode, SegmentPages,
                                    &SegmentBase);
        if (EFI_ERROR(Status)) {
            return Status;
        }
        SetMem((VOID *)(UINTN)SegmentBase, SegmentPages * 4096, 0);
        if (ProgramHeader->SizeInFile > 0) {
            CopyMem((VOID *)(UINTN)ProgramHeader->PhysicalAddress,
                    (VOID *)(UINTN)(ElfBuffer + ProgramHeader->Offset),
                    (UINTN)ProgramHeader->SizeInFile);
        }
    }

    *OutEntry = FileHeader->Entry;
    return EFI_SUCCESS;
}

EFI_STATUS LoadElfPayload(EFI_HANDLE ImageHandle, SIMPLE_BOOT_CONFIG *BootConfig) {
    EFI_STATUS           Status;
    EFI_PHYSICAL_ADDRESS ElfBuffer = 0;
    UINTN                FileSize = 0;
    UINT64               Entry = 0;

    if (BootConfig == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    Status = ReadPayloadFromBootVolume(ImageHandle, &ElfBuffer, &FileSize);
    if (EFI_ERROR(Status)) {
        return Status;
    }

    Status = LoadProgramHeaders(ElfBuffer, FileSize, &Entry);
    if (EFI_ERROR(Status)) {
        return Status;
    }

    BootConfig->EntryAddress = Entry;
    return EFI_SUCCESS;
}
