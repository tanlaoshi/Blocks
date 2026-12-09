/*
 * SimpleBootConfig.h — 教学用极简交接包（≠ 现网 UEFI_BOOT_CONFIG 656 字节）
 *
 * 只保留画屏所需字段 + ELF 入口地址。Video 放在偏移 0，
 * 所以入口拿到的指针也可以直接当「视频信息指针」用。
 *
 * 布局（小端，x86_64）：
 *   +0   FrameBufferBase      UINT64
 *   +8   FrameBufferSize      UINT64
 *   +16  HorizontalResolution UINT32
 *   +20  VerticalResolution   UINT32
 *   +24  PixelsPerScanLine    UINT32
 *   +28  （对齐填充 4 字节）
 *   +32  EntryAddress         UINT64
 */
#ifndef SIMPLE_BOOT_CONFIG_H
#define SIMPLE_BOOT_CONFIG_H

typedef struct {
    UINT64 FrameBufferBase;
    UINT64 FrameBufferSize;
    UINT32 HorizontalResolution;
    UINT32 VerticalResolution;
    UINT32 PixelsPerScanLine;
} SIMPLE_VIDEO_CONFIG;

typedef struct {
    SIMPLE_VIDEO_CONFIG Video;
    UINT64              EntryAddress;
} SIMPLE_BOOT_CONFIG;

#if defined(__GNUC__)
_Static_assert(sizeof(SIMPLE_VIDEO_CONFIG) == 32, "SIMPLE_VIDEO_CONFIG size");
_Static_assert(sizeof(SIMPLE_BOOT_CONFIG) == 40, "SIMPLE_BOOT_CONFIG size");
_Static_assert(__builtin_offsetof(SIMPLE_BOOT_CONFIG, Video) == 0, "Video off");
_Static_assert(__builtin_offsetof(SIMPLE_BOOT_CONFIG, EntryAddress) == 32,
               "EntryAddress off");
#endif

#endif
