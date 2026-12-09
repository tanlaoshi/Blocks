#!/bin/bash
#
# 编出 Payload.elf（装到 0x100000）
#
# 依赖：gcc、ld（binutils）。无需 nasm。
#
set -eo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR"

gcc -c -ffreestanding -fno-stack-protector -m64 -o Payload.o Payload.S
ld -nostdlib -T link.ld -o Payload.elf Payload.o

echo "OK  $SCRIPT_DIR/Payload.elf"
ls -lh Payload.elf
readelf -h Payload.elf | sed -n '1,20p'
