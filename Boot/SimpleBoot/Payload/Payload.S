/*
 * Payload.S — 教学载荷：读 SIMPLE_BOOT_CONFIG*，填一块红色矩形，然后 hlt
 *
 * 入口约定（与 JumpToPayload / BootPkg JumpToKernel 相同）：
 *   UEFI/MS ABI 首参在 RCX；若 RCX 为空则回退 RDI（System V）。
 *
 * 结构体偏移（见 SimpleBootConfig.h）：
 *   +0  FrameBufferBase
 *   +8  FrameBufferSize
 *   +16 HorizontalResolution
 *   +20 VerticalResolution
 *   +24 PixelsPerScanLine
 *
 * 像素格式：QEMU/多数 PC GOP 为 BGRX；0x000000FF = 红。
 * 链接：物理址 0x100000（见 link.ld）。
 */
        .code64
        .section .text
        .global _start
        .type   _start, @function
_start:
        /* r8 = BootConfig* */
        movq    %rcx, %r8
        testq   %r8, %r8
        jnz     1f
        movq    %rdi, %r8
1:
        testq   %r8, %r8
        jz      halt

        movq    0(%r8), %rdi          /* FrameBufferBase */
        movl    16(%r8), %r9d         /* Width */
        movl    20(%r8), %r10d        /* Height */
        movl    24(%r8), %r11d        /* PixelsPerScanLine */

        testq   %rdi, %rdi
        jz      halt
        cmpl    $132, %r9d            /* 需要至少 100+32 宽 */
        jb      halt
        cmpl    $132, %r10d
        jb      halt
        cmpl    $100, %r11d
        jb      halt

        /*
         * 在 (100,100) 画 32×32 红块。
         * 字节偏移 = (y * PixelsPerScanLine + x) * 4
         */
        movl    $100, %ecx            /* y */
y_loop:
        movl    $100, %edx            /* x */
        movl    %ecx, %eax
        imull   %r11d, %eax           /* y * pitch_pixels */
        addl    %edx, %eax
        shll    $2, %eax
        movq    %rdi, %rsi
        addq    %rax, %rsi
x_loop:
        movl    $0x000000FF, (%rsi)   /* BGRX red */
        addq    $4, %rsi
        incl    %edx
        cmpl    $132, %edx
        jb      x_loop
        incl    %ecx
        cmpl    $132, %ecx
        jb      y_loop

halt:
        cli
2:
        hlt
        jmp     2b

        .size   _start, .-_start
