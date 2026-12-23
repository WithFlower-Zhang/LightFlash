# 轻写 · LightFlash

Windows 10 x64 原生中文磁盘镜像写入工具。界面和写入引擎使用 C / Win32，设备查询和分区还原使用 Windows PowerShell 的 Storage 模块。

> **写入和还原都可能导致目标磁盘全部数据丢失。** 先备份，并按磁盘编号、型号和容量核对目标。还原会创建新的 exFAT 分区，不能恢复旧分区布局或文件。

## 功能

- ISO、IMG、RAW、DD、BIN 原始镜像写入，进度和速度显示
- 外接磁盘容量信息、受保护磁盘过滤和系统盘保护
- 停止写入、重建为 exFAT 数据分区
- 显示版本和更新时间；从 GitHub Releases 检查新版本并打开发布页

## 使用

从 [GitHub Releases](https://github.com/WithFlower-Zhang/LightFlash-the-image-write-tool/releases/latest) 下载 `LightFlash.exe`，放在本机内置盘运行并同意管理员权限请求。程序未签名。

程序原样写入镜像，不转换 Windows 安装 ISO，不保证可启动，不做写后回读校验。参阅 [README.txt](README.txt)。

## 构建与测试

将 Zig 0.13.0 加入 PATH，运行 `build.cmd`。`main.c` 包含 `drive.c`，使用预编译资源 `app.res`。更新编译器或资源后可用 `python resources.py` 重建资源。

```bat
zig cc -target x86_64-windows-gnu -O0 test.c -luser32 -o test.exe
test.exe
```

已用临时文件和模拟磁盘信息测试，未在真实 U 盘上验证写入和分区还原。首次使用建议用无重要数据的备用盘测试。

**v1.1.0 EXE SHA-256**：`E60CB33ABD8B635986B592A6D51799582C2BD2ECF726DD934776F35B2B192493`