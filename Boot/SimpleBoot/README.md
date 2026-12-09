# SimpleBoot —— 教学用极简 UEFI 引导

面向《操作系统养成》·x86（先 QEMU）。  
本目录是 **新包**，**不改**、**不替代** 现网 [`../BootPkg/`](../BootPkg/)。

## 做什么

一条最短路径：

1. 找 GOP，拿到线性帧缓冲（LFB）参数  
2. 从本 EFI 所在卷读 `Payload.elf`（或 `Kernel.elf`），按 ELF `PT_LOAD` 装到物理址  
3. `ExitBootServices` 后跳进入口，**MS ABI 首参在 RCX**：`Entry(SIMPLE_BOOT_CONFIG*)`

载荷（`Payload/Payload.S`）用交接包里的 `FrameBufferBase` 在 `(100,100)` 画一块 **32×32 红矩形**，然后 `hlt`。

## 不做什么

| 现网 BootPkg 有 | SimpleBoot |
| --- | --- |
| 串口 COM1 | ❌ 没有 |
| EDID / BLOCKS.DB 选模 / 主题清屏 | ❌ 沿用固件当前可用模式 |
| ACPI RSDP / xHCI / 启动盘 GUID | ❌ |
| BLOCKS.ID / ROOT.CFG 认卷 | ❌ 只读启动卷上的固定路径 |
| 把 MemoryMap 交给载荷 | ❌（见下） |
| 656 字节 `UEFI_BOOT_CONFIG` | ❌ 只有 40 字节教学包 |

**MemoryMap**：UEFI 规定 `ExitBootServices` 必须带 `MapKey`，所以代码里仍有一小段 `GetMemoryMap` 循环。  
这是 **「教学可忽略的样板」**——课堂上可以跳过细讲，只要知道「为了退出 Boot Services 必须先拿 MapKey」。

## 交接结构体

见 `SimpleBootConfig.h`（Video 在偏移 0）：

| 偏移 | 字段 |
| --- | --- |
| 0 | `FrameBufferBase` |
| 8 | `FrameBufferSize` |
| 16 | `HorizontalResolution` |
| 20 | `VerticalResolution` |
| 24 | `PixelsPerScanLine` |
| 32 | `EntryAddress`（Boot 填好后跳转用；载荷通常不读） |

像素字节 Pitch = `PixelsPerScanLine × 4`（按 32bpp）。QEMU 常见 BGRX。

## 怎么编 / 怎么跑（给谭打字录屏）

本机仓库根假设为 `~/Blocks`（你若是 `/home/tank/Blocks` 自行替换）。

### 0. 一次性依赖（缺什么装什么；Agent 不代装）

```bash
sudo apt install build-essential nasm qemu-system-x86 ovmf mtools
```

- `nasm`：编 EDK2 `BaseLib` 需要（与编 BootPkg 相同）  
- 还需要本仓已有的裁剪 EDK2：`Boot/EDK2/`  

首次在本机编 Boot 时若提示缺 `GenFw`，`build.sh` 会自动 `make -C Boot/EDK2/BaseTools/Source/C`。

### 1. 编教学 Boot → `BOOTX64.EFI`

```bash
cd ~/Blocks/Boot/SimpleBoot
chmod +x build.sh Payload/build.sh run-qemu.sh
./build.sh
```

产物：

- `Boot/SimpleBoot/Build/BOOTX64.EFI`
- 已拷到 `Boot/SimpleBoot/EspDemo/EFI/BOOT/BOOTX64.EFI`

### 2. 编极简载荷 → `Payload.elf`

```bash
cd ~/Blocks/Boot/SimpleBoot/Payload
./build.sh
cp -f Payload.elf ../EspDemo/Payload.elf
```

### 3. QEMU 看红块

```bash
cd ~/Blocks/Boot/SimpleBoot
./run-qemu.sh
```

期望：窗口里 roughly 左上偏内出现一小块红色，机器停住（`hlt`）。  
无图形环境时脚本会 `-display none`；有 `DISPLAY` 时用 GTK。

### 可选：接到现网 Runtime 双盘试跑

若只想换 EFI/ELF、仍用 `Runtime/run.sh`：

```bash
cp -f ~/Blocks/Boot/SimpleBoot/Build/BOOTX64.EFI \
      ~/Blocks/Runtime/Esp/X64/EFI/BOOT/BOOTX64.EFI
cp -f ~/Blocks/Boot/SimpleBoot/Payload/Payload.elf \
      ~/Blocks/Runtime/RootFs/X64/Kernel.elf
cd ~/Blocks/Runtime && ./run.sh --no-sync
```

注意：SimpleBoot **只读启动卷（ESP）** 上的 `Payload.elf` / `Kernel.elf`。  
上面把 ELF 放到 RootFs 时，还须在 **ESP** 上也放一份，例如：

```bash
cp -f ~/Blocks/Boot/SimpleBoot/Payload/Payload.elf \
      ~/Blocks/Runtime/Esp/X64/Payload.elf
```

教学演示优先用本目录的 `./run-qemu.sh`（单盘 FAT，路径最直观）。

## 和 BootPkg 的关系（对照表）

| | BootPkg | SimpleBoot |
| --- | --- | --- |
| 包路径 | `Boot/BootPkg/` | `Boot/SimpleBoot/` |
| DSC | `Boot.dsc` | `SimpleBoot.dsc` |
| 构建 | `Boot/build.sh` | `SimpleBoot/build.sh`（同一套 `Boot/EDK2`） |
| 入口编排 | `Boot.c` 六步 | `SimpleBoot.c` 三步 |
| GOP | `Video/`（Score/Edid/Theme） | `GraphicsOutput.c` |
| 读 ELF | `LoadKernel/` + Volume 认盘 | `LoadElf.c`（启动卷固定路径） |
| 跳转 | `JumpToKernel.c` | `JumpToPayload.c`（同样 RCX） |
| 交接头 | `UefiBootConfig.h`（656B） | `SimpleBootConfig.h`（40B） |

学完这条线再回 BootPkg：多出来的串口、选模、认盘、USB/ACPI 都是「课堂后面才需要的肉」。

## 目录

```text
Boot/SimpleBoot/
  SimpleBoot.c / .dsc / .inf
  SimpleBootConfig.h      # 交接包
  GraphicsOutput.c        # GOP → Video 字段
  LoadElf.c               # 读盘 + PT_LOAD
  JumpToPayload.c         # MapKey 样板 + ExitBootServices + 跳转
  Payload/                # 画红块的 ELF 桩
  EspDemo/                # 演示用 ESP 树
  build.sh / run-qemu.sh
  README.md               # 本文件
```
