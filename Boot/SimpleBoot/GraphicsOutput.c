/*
 * GraphicsOutput.c — 定位 GOP，沿用/设一个可用 LFB 模式，填 SIMPLE_VIDEO_CONFIG
 *
 * 相对 BootPkg/Video/：无 EDID、无 BLOCKS.DB、无打分表；QEMU 上通常直接沿用固件当前模式。
 */
#include <Protocol/GraphicsOutput.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>

#include "SimpleBootPrivate.h"

STATIC BOOLEAN GraphicsModeHasLinearFramebuffer(
    const EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info) {
    if (Info == NULL) {
        return FALSE;
    }
    if (Info->PixelFormat == PixelBltOnly) {
        return FALSE;
    }
    if (Info->HorizontalResolution < 640 || Info->VerticalResolution < 480) {
        return FALSE;
    }
    return TRUE;
}

EFI_STATUS FillGraphicsOutput(EFI_HANDLE ImageHandle,
                              SIMPLE_VIDEO_CONFIG *VideoConfig) {
    EFI_STATUS                            Status;
    EFI_GRAPHICS_OUTPUT_PROTOCOL          *GraphicsOutput = NULL;
    UINTN                                 HandleCount = 0;
    EFI_HANDLE                            *HandleBuffer = NULL;
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION  *ModeInfo = NULL;
    UINTN                                 InfoSize = 0;
    UINTN                                 ChosenMode = 0;
    BOOLEAN                               Found = FALSE;
    UINTN                                 ModeIndex;

    if (VideoConfig == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiGraphicsOutputProtocolGuid,
                                     NULL, &HandleCount, &HandleBuffer);
    if (EFI_ERROR(Status) || HandleCount == 0) {
        return EFI_NOT_FOUND;
    }

    Status = gBS->OpenProtocol(HandleBuffer[0], &gEfiGraphicsOutputProtocolGuid,
                               (VOID **)&GraphicsOutput, ImageHandle, NULL,
                               EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    gBS->FreePool(HandleBuffer);
    if (EFI_ERROR(Status) || GraphicsOutput == NULL || GraphicsOutput->Mode == NULL) {
        return EFI_NOT_FOUND;
    }

    /* 固件当前模式可用则直接沿用（QEMU 最稳，避免无谓 SetMode） */
    if (GraphicsOutput->Mode->Info != NULL &&
        GraphicsModeHasLinearFramebuffer(GraphicsOutput->Mode->Info)) {
        ChosenMode = (UINTN)GraphicsOutput->Mode->Mode;
        Found = TRUE;
    } else {
        for (ModeIndex = 0; ModeIndex < GraphicsOutput->Mode->MaxMode; ModeIndex++) {
            Status = GraphicsOutput->QueryMode(GraphicsOutput, ModeIndex,
                                               &InfoSize, &ModeInfo);
            if (EFI_ERROR(Status) || ModeInfo == NULL) {
                continue;
            }
            if (GraphicsModeHasLinearFramebuffer(ModeInfo)) {
                ChosenMode = ModeIndex;
                Found = TRUE;
                gBS->FreePool(ModeInfo);
                break;
            }
            gBS->FreePool(ModeInfo);
            ModeInfo = NULL;
        }
    }

    if (!Found) {
        return EFI_UNSUPPORTED;
    }

    if ((UINTN)GraphicsOutput->Mode->Mode != ChosenMode) {
        Status = GraphicsOutput->SetMode(GraphicsOutput, ChosenMode);
        if (EFI_ERROR(Status)) {
            return Status;
        }
    }

    VideoConfig->FrameBufferBase = GraphicsOutput->Mode->FrameBufferBase;
    VideoConfig->FrameBufferSize = GraphicsOutput->Mode->FrameBufferSize;
    VideoConfig->HorizontalResolution =
        GraphicsOutput->Mode->Info->HorizontalResolution;
    VideoConfig->VerticalResolution =
        GraphicsOutput->Mode->Info->VerticalResolution;
    VideoConfig->PixelsPerScanLine =
        GraphicsOutput->Mode->Info->PixelsPerScanLine;
    return EFI_SUCCESS;
}
