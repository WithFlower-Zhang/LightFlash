# 轻写 LightFlash

**轻量级 Windows 磁盘镜像写入工具**  
版本：**v1.1.0** · 更新日期：**2026-12-23** · 目标平台：**Windows 10 x64**

轻写使用 C 语言和 Win32 API 编写，面向需要把可启动磁盘镜像写入 U 盘、移动硬盘或存储卡的用户。它提供简洁的中文界面、设备容量信息、进度与速度显示、写入中止，以及将镜像写过的 U 盘重新初始化为普通数据盘的功能。

> **重要：写入镜像或还原分区会破坏目标磁盘上的数据。请先备份，并在每次操作前核对磁盘编号、型号和容量。**

## 软件界面

下图是根据程序界面绘制的**布局示意图**，设备名称、容量和进度为示例，并非实时运行截图。

![轻写 LightFlash 界面布局示意图](screenshot-ui.svg)

## 功能简介

- 将 ISO、IMG、RAW、DD、BIN 等镜像文件按原始字节写入磁盘。
- 显示可移动磁盘的编号、型号、盘符和容量，并检查镜像是否超过目标容量。
- 显示写入百分比和速度；可请求停止写入。
- 默认过滤系统盘和受保护磁盘。关闭过滤不会解除系统盘、启动盘的强制保护。
- 将目标盘现有分区清除，并创建一个尽量占满磁盘的 exFAT 数据分区。
- 显示程序版本和更新时间；可查询 GitHub Releases，并在发现新版本时打开发布页面。
- 免安装单文件 EXE；启动时请求管理员权限。

## 下载与运行

前往 [GitHub Releases](https://github.com/WithFlower-Zhang/LightFlash-the-image-write-tool/releases/latest) 下载 `LightFlash.exe`。

1. 将程序和镜像文件放在电脑的内置磁盘上，不要放在准备写入或还原的移动盘。
2. 双击程序并在 Windows 提示时允许管理员权限。
3. 插入目标设备，点击“刷新磁盘”，按磁盘编号、设备型号和容量辨认设备。
4. 选择镜像文件并选择目标磁盘。程序不会自动替你选定目标盘。
5. 再次确认提示中的目标信息后，点击“开始写入”。写入期间不要拔出设备。
6. 完成后通过 Windows 的“安全删除硬件”弹出设备。

### 还原普通 U 盘

选择目标设备后点击“还原为普通 U 盘”，并仔细阅读二次确认提示。程序会删除现有分区、重新初始化磁盘并格式化为 exFAT。此操作不能恢复旧文件、原有分区或原先多分区布局。

## 注意事项与限制

- **目标盘会被改写。** 镜像写入会覆盖磁盘开头的数据和分区信息；还原操作会删除现有分区。操作前备份目标盘。
- 磁盘编号可能在插拔设备后变化。每次刷新后都要重新核对编号、容量和型号；操作过程中不要换盘。
- “过滤系统盘及受保护磁盘”控制列表中受保护设备的显示。系统盘和启动盘始终不可写。
- 镜像需为适合直接写盘的原始镜像。程序不解压、不转换、不校验镜像内容，也不保证镜像支持启动。普通 Windows 安装 ISO 通常需要专用安装介质制作工具。
- 停止写入会在当前数据块结束后停止。已经写入的内容无法回滚，目标盘可能处于不可用或分区不完整状态。
- 写入完成后建议安全弹出。若 Windows 提示格式化刚写入的启动镜像，请取消该提示。
- 更新检查访问公开 GitHub Releases API；需要网络连接。该功能提示新版本并打开发布页面，不会静默下载或替换程序。
- 本程序未进行真实 U 盘破坏性写入和分区还原验证。首次使用请选一只无重要数据的备用设备。程序未签名，Windows SmartScreen 可能显示来源提示。

## 二次开发

### 项目结构

| 文件 | 用途 |
|---|---|
| `main.c` | Win32 窗口、控件、进度显示和 GitHub 更新检查 |
| `drive.c` | 磁盘枚举、安全条件、镜像复制、取消和分区还原 |
| `test.c` | 临时文件复制、扇区对齐、取消及磁盘列表解析测试 |
| `build.cmd` | Windows x64 构建脚本 |
| `app.manifest` | 管理员权限、Common Controls 和 Windows 兼容声明 |
| `app.rc`、`app.res`、`light.ico` | 应用图标和嵌入式清单资源 |
| `resources.py` | 从图标与清单重新生成 `app.res` |
| `README.txt` | 简要离线操作说明 |

### 构建

构建环境：Windows、Python 3（仅重建资源时需要）和 Zig 0.13.0。将 Zig 加入 PATH 后，在项目目录运行：

```bat
build.cmd
```

脚本使用 Zig 的 C 编译器生成 x86-64 Windows GUI 程序，链接 Win32 Common Controls、Common Dialog、GDI、User32、WinHTTP 和 Shell32。若调整应用清单或图标，运行：

```bat
python resources.py
build.cmd
```

### 运行临时文件测试

测试程序只操作临时文件，不需要目标 U 盘：

```bat
zig cc -target x86_64-windows-gnu -O0 test.c -luser32 -o test.exe
test.exe
```

测试覆盖多块复制、512/4096 字节扇区补齐、取消写入和模拟磁盘列表解析。它不代替真实设备兼容性或破坏性操作验证。

### 更新检查配置

GitHub Releases API 仓库地址、发布页面地址、当前语义版本和构建日期定义在 `main.c` 文件开头。发布新版本时应同步更新这些值、编译 EXE、更新发布说明，并在 GitHub 创建匹配的 Release tag；否则客户端可能仍把新版本识别为旧版本。

## 项目与发布

- 仓库：[WithFlower-Zhang/LightFlash-the-image-write-tool](https://github.com/WithFlower-Zhang/LightFlash-the-image-write-tool)
- 下载：[最新 GitHub Release](https://github.com/WithFlower-Zhang/LightFlash-the-image-write-tool/releases/latest)
- 当前版本：[`v1.1.0`](https://github.com/WithFlower-Zhang/LightFlash-the-image-write-tool/releases/tag/v1.1.0)

本仓库尚未声明开源许可证。使用、修改或再分发前，请先与仓库所有者确认授权。
