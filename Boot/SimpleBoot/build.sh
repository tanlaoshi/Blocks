#!/bin/bash
#
# SimpleBoot/build.sh — 编出教学用 BOOTX64.EFI（复用 Boot/EDK2，不另起工具链）
#
# WORKSPACE     = Boot/
# PACKAGES_PATH = Boot/ : Boot/EDK2/
# 包            = Boot/SimpleBoot/
#
set -eo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BOOT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
cd "$BOOT_ROOT"

EDK2_ROOT="$BOOT_ROOT/EDK2"
if [ ! -f "$EDK2_ROOT/edksetup.sh" ] || [ ! -d "$EDK2_ROOT/MdePkg" ] || [ ! -d "$EDK2_ROOT/BaseTools" ]; then
    echo "error: 找不到裁剪 EDK2（需要 $EDK2_ROOT/{edksetup.sh,MdePkg,BaseTools}）" >&2
    exit 1
fi

# 与 BootPkg/build.sh 相同：Conf 只用 EDK2/Conf；勿在 Boot/ 下另造 Conf
rm -rf "$BOOT_ROOT/Conf"
rm -f "$EDK2_ROOT/SimpleBoot" "$EDK2_ROOT/BootPkg" "$EDK2_ROOT/ToyBoot"

export WORKSPACE="$BOOT_ROOT"
export PACKAGES_PATH="$BOOT_ROOT:$EDK2_ROOT"
export EDK_TOOLS_PATH="$EDK2_ROOT/BaseTools"
export CONF_PATH="$EDK2_ROOT/Conf"
unset EDK_TOOLS_BIN || true

# shellcheck disable=SC1091
set --
# edksetup.sh 会读 $@
source "$EDK2_ROOT/edksetup.sh"

if ! command -v build >/dev/null 2>&1; then
    echo "error: edksetup 后仍无 build（检查 $EDK_TOOLS_PATH/BinWrappers/PosixLike）" >&2
    exit 1
fi

# 包装脚本始终存在；真正缺的是 Source/C/bin/GenFw
if [ ! -x "$EDK2_ROOT/BaseTools/Source/C/bin/GenFw" ]; then
    echo "Building BaseTools C (GenFw)…"
    make -C "$EDK2_ROOT/BaseTools/Source/C" -j"$(nproc 2>/dev/null || echo 2)"
fi
if ! command -v nasm >/dev/null 2>&1; then
    echo "error: 缺少 nasm（EDK2 BaseLib 需要）。请安装：sudo apt install nasm" >&2
    exit 1
fi

command build -a X64 -p SimpleBoot/SimpleBoot.dsc -t GCC

EFI_OUT="$WORKSPACE/Build/SimpleBoot/DEBUG_GCC/X64/SimpleBoot.efi"
if [ ! -f "$EFI_OUT" ]; then
    EFI_OUT="$(ls "$WORKSPACE"/Build/SimpleBoot/*/X64/*.efi 2>/dev/null | head -1 || true)"
fi
if [ -z "${EFI_OUT:-}" ] || [ ! -f "$EFI_OUT" ]; then
    echo "Build failed: SimpleBoot.efi not found under Build/SimpleBoot/" >&2
    exit 1
fi

OUT_DIR="$SCRIPT_DIR/Build"
mkdir -p "$OUT_DIR" "$SCRIPT_DIR/EspDemo/EFI/BOOT"
cp -f "$EFI_OUT" "$OUT_DIR/BOOTX64.EFI"
cp -f "$EFI_OUT" "$OUT_DIR/SimpleBoot.efi"
cp -f "$EFI_OUT" "$SCRIPT_DIR/EspDemo/EFI/BOOT/BOOTX64.EFI"

# 若已编过 Payload，一并放进演示 ESP
if [ -f "$SCRIPT_DIR/Payload/Payload.elf" ]; then
    cp -f "$SCRIPT_DIR/Payload/Payload.elf" "$SCRIPT_DIR/EspDemo/Payload.elf"
fi

echo "=========================================="
echo "SimpleBoot OK"
echo "Installed: $OUT_DIR/BOOTX64.EFI"
echo "EspDemo  : $SCRIPT_DIR/EspDemo/EFI/BOOT/BOOTX64.EFI"
ls -lh "$OUT_DIR/BOOTX64.EFI"
echo "=========================================="
echo "下一步：cd $SCRIPT_DIR/Payload && ./build.sh"
echo "        再把 Payload.elf 拷进 EspDemo/，然后 ./run-qemu.sh"
