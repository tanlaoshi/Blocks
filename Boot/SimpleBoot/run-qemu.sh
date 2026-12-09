#!/bin/bash
#
# run-qemu.sh — 只用 SimpleBoot 演示 ESP 跑 QEMU（不碰 Runtime/ 双盘）
#
# 需要：
#   - qemu-system-x86_64
#   - OVMF：/usr/share/OVMF/OVMF_CODE_4M.fd（或设 OVMF_CODE）
#   - EspDemo/EFI/BOOT/BOOTX64.EFI + EspDemo/Payload.elf
#   - mtools（mformat / mcopy）用来打一张 FAT 启动盘镜像
#
# 缺包时请本机安装（Agent 不代装）：
#   sudo apt install qemu-system-x86 ovmf mtools
#
set -eo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR"

ESP_DIR="$SCRIPT_DIR/EspDemo"
IMG="$SCRIPT_DIR/Build/simpleboot-esp.img"
OVMF_CODE="${OVMF_CODE:-/usr/share/OVMF/OVMF_CODE_4M.fd}"
OVMF_VARS_TEMPLATE="${OVMF_VARS:-/usr/share/OVMF/OVMF_VARS_4M.fd}"
OVMF_VARS_RUNTIME="$SCRIPT_DIR/Build/OVMF_VARS.fd"

if [ ! -f "$ESP_DIR/EFI/BOOT/BOOTX64.EFI" ]; then
    echo "error: 缺少 $ESP_DIR/EFI/BOOT/BOOTX64.EFI（先 ./build.sh）" >&2
    exit 1
fi
if [ ! -f "$ESP_DIR/Payload.elf" ]; then
    if [ -f "$SCRIPT_DIR/Payload/Payload.elf" ]; then
        cp -f "$SCRIPT_DIR/Payload/Payload.elf" "$ESP_DIR/Payload.elf"
    else
        echo "error: 缺少 Payload.elf（cd Payload && ./build.sh）" >&2
        exit 1
    fi
fi
if [ ! -f "$OVMF_CODE" ]; then
    echo "error: 找不到 OVMF_CODE（$OVMF_CODE）" >&2
    echo "  sudo apt install ovmf" >&2
    exit 1
fi
for Cmd in qemu-system-x86_64 mformat mcopy; do
    if ! command -v "$Cmd" >/dev/null 2>&1; then
        echo "error: 缺少命令 $Cmd" >&2
        echo "  sudo apt install qemu-system-x86 mtools" >&2
        exit 1
    fi
done

mkdir -p "$SCRIPT_DIR/Build"
if [ -f "$OVMF_VARS_TEMPLATE" ] && [ ! -f "$OVMF_VARS_RUNTIME" ]; then
    cp -f "$OVMF_VARS_TEMPLATE" "$OVMF_VARS_RUNTIME"
fi

# 64MiB FAT 镜像，写入 BOOTX64.EFI + Payload.elf
rm -f "$IMG"
truncate -s 64M "$IMG"
mformat -i "$IMG" -F ::
mmd -i "$IMG" ::/EFI
mmd -i "$IMG" ::/EFI/BOOT
mcopy -i "$IMG" "$ESP_DIR/EFI/BOOT/BOOTX64.EFI" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$IMG" "$ESP_DIR/Payload.elf" ::/Payload.elf

DISPLAY_ARGS=(-display gtk,zoom-to-fit=off)
if [ -z "${DISPLAY:-}" ]; then
    DISPLAY_ARGS=(-display none)
fi

QEMU_VARS_ARGS=()
if [ -f "$OVMF_VARS_RUNTIME" ]; then
    QEMU_VARS_ARGS=(-drive if=pflash,format=raw,file="$OVMF_VARS_RUNTIME")
fi

echo "启动 QEMU（期望屏上 (100,100) 处出现 32×32 红块后停住）…"
exec qemu-system-x86_64 \
    -machine q35,accel=tcg \
    -cpu qemu64 \
    -m 512M \
    -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
    "${QEMU_VARS_ARGS[@]}" \
    -drive file="$IMG",format=raw,if=virtio \
    "${DISPLAY_ARGS[@]}" \
    -serial stdio \
    -net none
