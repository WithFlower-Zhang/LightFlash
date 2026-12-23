# 轻写 · LightFlash
一款轻量化、易操作、无广告的绿色免费镜像写入工具，基于C语言编写，可将ISO、IMG等原始镜像直接写入磁盘。
<img width="643" height="560" alt="image" src="https://github.com/user-attachments/assets/59ae5c8c-d310-4696-9af8-460b18df24d9" />

Windows 10 x64 原生中文磁盘镜像写入工具。界面和写入引擎使用 C / Win32，设备查询和分区还原使用 Windows PowerShell 的 Storage 模块。

> **写入和还原都可能导致目标磁盘全部数据丢失。** 先备份，并按磁盘编号、型号和容量核对目标。还原会创建新的 exFAT 分区，不能恢复旧分区布局或文件。

## 使用

1. 从 [v1.0.0 发布页](../../releases/tag/v1.0.0) 下载 `LightFlash.exe`，在本机内置盘运行并同意管理员权限请求。程序未签名。
2. 选择未压缩的 ISO、IMG、RAW、DD 或 BIN 原始镜像，刷新并选择目标设备。系统盘和启动盘即使显示也不可写。
3. 确认后开始写入。界面显示进度和速度，停止不会撤销已写内容。完成后安全弹出设备。

程序原样写入镜像，不转换 Windows 安装 ISO，不保证可启动，不做写后回读校验。参阅[使用说明](README.txt)。

## 构建与测试

将 Zig 0.13.0 加入 PATH，运行 `build.cmd`。`main.c` 包含 `drive.c`，使用预编译资源 `app.res`。修改图标或权限清单后可运行 `python resources.py` 重新生成资源。

```bat
zig cc -target x86_64-windows-gnu -O0 test.c -luser32 -o test.exe
test.exe
```

已用临时文件和模拟磁盘信息测试，未在真实 U 盘上验证写入和分区还原。建议首次使用先用无重要数据的备用盘测试。

**v1.0.0 EXE SHA-256**：`F67EB7D0AD1F761517CB930783A059102F0273A4481891E062CF24C9613FBCF8`
