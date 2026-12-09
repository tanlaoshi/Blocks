/*
 * SimpleBootPrivate.h — SimpleBoot 包内声明
 */
#ifndef SIMPLE_BOOT_PRIVATE_H
#define SIMPLE_BOOT_PRIVATE_H

#include <Uefi.h>
#include <Protocol/GraphicsOutput.h>

#include "SimpleBootConfig.h"

EFI_STATUS FillGraphicsOutput(EFI_HANDLE ImageHandle,
                              SIMPLE_VIDEO_CONFIG *VideoConfig);
EFI_STATUS LoadElfPayload(EFI_HANDLE ImageHandle,
                          SIMPLE_BOOT_CONFIG *BootConfig);
EFI_STATUS JumpToPayload(EFI_HANDLE ImageHandle,
                         SIMPLE_BOOT_CONFIG *BootConfig);

#endif
