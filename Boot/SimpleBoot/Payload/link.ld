/*
 * 教学载荷链接脚本：钉在物理 0x100000（与 BootPkg / 常见 Kernel 入口一致）
 */
ENTRY(_start)

SECTIONS
{
    . = 0x100000;
    .text : {
        *(.text)
        *(.text.*)
    }
    .rodata : {
        *(.rodata)
        *(.rodata.*)
    }
    .data : {
        *(.data)
        *(.data.*)
    }
    .bss : {
        *(.bss)
        *(.bss.*)
        *(COMMON)
    }
}
