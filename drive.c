#define UNICODE
#define _UNICODE
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#include <windows.h>

#include <commctrl.h>
#include <commdlg.h>
#include <stdio.h>
#include <wchar.h>
#include <winioctl.h>
#define N(a) (sizeof(a) / sizeof(*(a)))
#define BAD INVALID_HANDLE_VALUE
#define DONE (WM_APP + 1)
#define STEP (WM_APP + 2)
#define BLOCK (4 * 1024 * 1024)
typedef unsigned long long U64;
typedef struct {
  unsigned id, allowed;
  U64 size;
  WCHAR key[65], label[300];
} Disk;
static Disk list[128], target;
static int count, mode;
static HWND win;
static WCHAR image[1024], result[512];
static U64 length;
static volatile LONG cancel;
static BOOL success;
static void status(const WCHAR *s) { swprintf(result, N(result), L"%ls", s); }
static void error(const WCHAR *s) {
  DWORD e = GetLastError();
  swprintf(result, N(result), L"%ls（错误 %lu）", s, e);
}
// Only numeric IDs and a validated hex digest are passed to PowerShell.
#define PRE                                                                    \
  L"$ErrorActionPreference='Stop';$ProgressPreference='SilentlyContinue';["    \
  L"Console]::OutputEncoding=[Text.Encoding]::UTF8;"                           \
  L"$env:PSModulePath=$PSHOME+'\\Modules';Import-Module Storage;"              \
  L"function "                                                                 \
  L"key($d){$s=@($d.Path,$d.SerialNumber,$d.FriendlyName,$d.Size,$d.BusType) " \
  L"-join "                                                                    \
  L"'|';[BitConverter]::ToString([Security.Cryptography.SHA256]::Create()."    \
  L"ComputeHash([Text.Encoding]::UTF8.GetBytes($s))).Replace('-','')};"        \
  L"function safe($d){($d.BusType -in @('USB','SD','MMC')) -and ($d.IsBoot "   \
  L"-eq $false) -and ($d.IsSystem -eq $false) -and ($d.IsOffline -eq $false) " \
  L"-and ($d.IsReadOnly -eq $false) -and !$d.IsClustered -and $d.Size -gt 0 "  \
  L"-and !!$d.Path};"
#define SCAN                                                                   \
  L"foreach($d in Get-Disk){$a=[int](safe "                                    \
  L"$d);$l='';if($a){$l=(@(Get-Partition -DiskNumber $d.Number -ErrorAction "  \
  L"SilentlyContinue | Where-Object DriveLetter | ForEach-Object "             \
  L"{([string]$_.DriveLetter)+':'}) -join ' ')};"                              \
  L"$name=($d.FriendlyName -replace '[^\\p{L}\\p{N} ._+-]',' "                 \
  L"');[Console]::WriteLine(('{0} {1} {2} {3} {4} {5} {6}' -f "                \
  L"$d.Number,$a,$d.Size,(key $d),$d.BusType,$name,$l))}"
#define CHECK                                                                  \
  L"function checkedDisk{$d=Get-Disk -Number %u;if(!(safe $d) -or (key $d) "   \
  L"-ne '%ls'){throw 'Device changed'}; $d};$d=checkedDisk;"
#define RESTORE                                                                \
  L"if($d.PartitionStyle -ne 'RAW'){$d | Clear-Disk -RemoveData -RemoveOEM "   \
  L"-Confirm:$false};$d=checkedDisk;"                                          \
  L"$style=if($d.Size -ge 2TB){'GPT'}else{'MBR'};if($d.PartitionStyle -eq "    \
  L"'RAW'){$d | Initialize-Disk -PartitionStyle $style};$d=checkedDisk;"       \
  L"$p=$d | New-Partition -UseMaximumSize "                                    \
  L"-AssignDriveLetter;$d=checkedDisk;if($p.DiskNumber -ne $d.Number){throw "  \
  L"'Mismatch'};"                                                              \
  L"$p | Format-Volume -FileSystem exFAT -NewFileSystemLabel USB "             \
  L"-Confirm:$false | Out-Null;"
static char output[65536];
static BOOL storage(const WCHAR *script) {
  WCHAR exe[MAX_PATH], cmd[8192];
  GetSystemDirectoryW(exe, MAX_PATH);
  wcscat(exe, L"\\WindowsPowerShell\\v1.0\\powershell.exe");
  swprintf(cmd, N(cmd),
           L"\"%ls\" -NoLogo -NonInteractive -NoProfile -Command \"%ls%ls\"",
           exe, PRE, script);
  SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
  HANDLE rd, wr;
  if (!CreatePipe(&rd, &wr, &sa, 0))
    return FALSE;
  SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
  STARTUPINFOW si = {sizeof(si)};
  PROCESS_INFORMATION pi = {0};
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdOutput = si.hStdError = wr;
  BOOL ok = CreateProcessW(exe, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL,
                           NULL, &si, &pi);
  CloseHandle(wr);
  DWORD used = 0, n, code = 1;
  char buf[2048];
  if (ok) {
    while (ReadFile(rd, buf, sizeof(buf), &n, NULL) && n) {
      if (used + n < sizeof(output)) {
        memcpy(output + used, buf, n);
        used += n;
      } else
        ok = FALSE;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  }
  CloseHandle(rd);
  output[used] = 0;
  return ok && code == 0;
}
static void parseList(void) {
  WCHAR *text = calloc(sizeof(output), sizeof(WCHAR));
  if (!text)
    return;
  MultiByteToWideChar(CP_UTF8, 0, output, -1, text, sizeof(output));
  WCHAR *ctx = NULL;
  for (WCHAR *line = wcstok_s(text, L"\r\n", &ctx); line && count < 128;
       line = wcstok_s(NULL, L"\r\n", &ctx)) {
    Disk d = {0};
    if (*line == 0xfeff)
      line++;
    WCHAR *p = line;
    if (!iswdigit(*p))
      continue;
    d.id = wcstoul(p, &p, 10);
    if (*p++ != ' ' || (*p != '1' && *p != '0'))
      continue;
    d.allowed = *p++ - '0';
    if (*p++ != ' ')
      continue;
    d.size = wcstoull(p, &p, 10);
    if (*p++ != ' ' || wcsspn(p, L"0123456789ABCDEF") != 64 || p[64] != ' ')
      continue;
    wmemcpy(d.key, p, 64);
    WCHAR *desc = p + 65;
    if (wcslen(desc) > 160)
      desc[160] = 0;
    swprintf(d.label, N(d.label), L"%ls磁盘 %u   ·   %.2f GiB   ·   %ls",
             d.allowed ? L"" : L"[受保护] ", d.id, d.size / 1073741824., desc);
    list[count++] = d;
  }
  free(text);
  success = TRUE;
}
static void scan(void) {
  count = 0;
  if (!storage(SCAN)) {
    status(L"读取失败，请检查 Windows PowerShell 和存储服务。");
    return;
  }
  parseList();
}
static BOOL validate(BOOL restore) {
  WCHAR s[4096];
  swprintf(s, N(s), CHECK, target.id, target.key);
  if (restore)
    wcscat(s, RESTORE);
  if (!storage(s)) {
    status(restore ? L"还原未完成。请检查设备、关闭占用程序并刷新磁盘。"
                   : L"设备已变化或受保护。请刷新磁盘后重选。");
    return FALSE;
  }
  return TRUE;
}
static HANDLE openRW(WCHAR *p) {
  return CreateFileW(p, GENERIC_READ | GENERIC_WRITE,
                     FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0,
                     NULL);
}
static BOOL ctl(HANDLE h, DWORD c) {
  DWORD b;
  return DeviceIoControl(h, c, NULL, 0, NULL, 0, &b, NULL);
}
// Fail closed if a local volume cannot be mapped. Never dismount a spanned
// volume.
static BOOL lockVolumes(HANDLE *held, int *num) {
  WCHAR v[256];
  HANDLE iter = FindFirstVolumeW(v, N(v));
  if (iter == BAD)
    return FALSE;
  BOOL ok = FALSE;
  do {
    UINT kind = GetDriveTypeW(v);
    if (kind == DRIVE_CDROM || kind == DRIVE_REMOTE || kind == DRIVE_RAMDISK)
      continue;
    v[wcslen(v) - 1] = 0;
    HANDLE h = CreateFileW(v, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, 0, NULL);
    if (h == BAD) {
      if (GetLastError() == ERROR_NOT_READY)
        continue;
      break;
    }
    VOLUME_DISK_EXTENTS ex = {0};
    DWORD n;
    BOOL mapped = DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL,
                                  0, &ex, sizeof(ex), &n, NULL);
    DWORD e = GetLastError();
    CloseHandle(h);
    if (!mapped) {
      if (e == ERROR_NOT_READY || e == ERROR_NO_MEDIA_IN_DRIVE)
        continue;
      break;
    }
    if (ex.NumberOfDiskExtents != 1)
      break;
    if (ex.Extents[0].DiskNumber != target.id)
      continue;
    if (*num >= 128)
      break;
    h = openRW(v);
    if (h == BAD)
      break;
    held[(*num)++] = h;
    if (!DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL, 0, &ex,
                         sizeof(ex), &n, NULL) ||
        ex.NumberOfDiskExtents != 1 || ex.Extents[0].DiskNumber != target.id ||
        !ctl(h, FSCTL_LOCK_VOLUME) || !ctl(h, FSCTL_DISMOUNT_VOLUME))
      break;
  } while (FindNextVolumeW(iter, v, N(v)) ||
           (ok = GetLastError() == ERROR_NO_MORE_FILES, 0));
  FindVolumeClose(iter);
  return ok;
}
static BOOL copyImage(HANDLE src, HANDLE dest, DWORD sector) {
  BYTE *mem =
      VirtualAlloc(NULL, BLOCK, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
  if (!mem) {
    error(L"内存分配失败");
    return FALSE;
  }
  U64 pos = 0, start = GetTickCount64(), last = 0;
  BOOL ok = FALSE;
  while (pos < length) {
    if (InterlockedCompareExchange(&cancel, 0, 0)) {
      status(L"已停止。已写入的内容无法撤销，请重新写入或还原。");
      goto end;
    }
    DWORD need = (DWORD)min(length - pos, BLOCK), got = 0, put = 0,
          pad = (need + sector - 1) / sector * sector;
    if (!ReadFile(src, mem, need, &got, NULL) || got != need) {
      error(L"读取镜像失败");
      goto end;
    }
    ZeroMemory(mem + need, pad - need);
    if (!WriteFile(dest, mem, pad, &put, NULL) || put != pad) {
      error(L"写入失败，目标内容可能不完整");
      goto end;
    }
    pos += need;
    U64 now = GetTickCount64();
    if (now - last >= 150) {
      PostMessageW(win, STEP, (WPARAM)(pos * 1000. / length),
                   (LPARAM)(pos * 1000. / (now - start + 1) / 1048576.));
      last = now;
    }
  }
  ok = TRUE;
end:
  if (!FlushFileBuffers(dest)) {
    error(L"刷新磁盘缓存失败");
    ok = FALSE;
  }
  VirtualFree(mem, 0, MEM_RELEASE);
  return ok;
}
static void flash(void) {
  WCHAR name[64];
  swprintf(name, N(name), L"\\\\.\\PhysicalDrive%u", target.id);
  HANDLE src = CreateFileW(image, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
  HANDLE dest = BAD, held[128];
  int num = 0;
  LARGE_INTEGER size;
  DWORD n;
  DISK_GEOMETRY geo;
  if (src == BAD || !GetFileSizeEx(src, &size) ||
      (U64)size.QuadPart != length) {
    status(L"镜像无法打开或大小已变化，请重新选择。");
    goto out;
  }
  dest = openRW(name);
  if (dest == BAD) {
    error(L"无法打开目标磁盘");
    goto out;
  }
  if (!validate(FALSE))
    goto out;
  if (!DeviceIoControl(dest, IOCTL_DISK_GET_LENGTH_INFO, NULL, 0, &size,
                       sizeof(size), &n, NULL) ||
      (U64)size.QuadPart != target.size ||
      !DeviceIoControl(dest, IOCTL_DISK_GET_DRIVE_GEOMETRY, NULL, 0, &geo,
                       sizeof(geo), &n, NULL)) {
    status(L"磁盘容量或扇区信息核对失败。");
    goto out;
  }
  DWORD sec = geo.BytesPerSector;
  if (!sec || sec > 65536 || BLOCK % sec || !length ||
      length > target.size / sec * sec) {
    status(L"镜像过大或扇区不兼容。");
    goto out;
  }
  if (cancel) {
    status(L"已取消写入。");
    goto out;
  }
  if (!lockVolumes(held, &num)) {
    status(L"无法锁定卷，请关闭占用程序，并将镜像和本程序放在其他盘。");
    goto out;
  }
  success = copyImage(src, dest, sec);
  ctl(dest, IOCTL_DISK_UPDATE_PROPERTIES);
  if (success)
    status(L"写入完成，缓存已刷新。请通过系统安全弹出设备。");
out:
  while (num)
    CloseHandle(held[--num]);
  if (dest != BAD)
    CloseHandle(dest);
  if (src != BAD)
    CloseHandle(src);
}
static BOOL separateDisk(const WCHAR *path) {
  WCHAR v[2048];
  HANDLE file = CreateFileW(
      path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
      OPEN_EXISTING, 0, NULL);
  if (file == BAD)
    return FALSE;
  DWORD n = GetFinalPathNameByHandleW(file, v, N(v), VOLUME_NAME_GUID);
  CloseHandle(file);
  if (!n || n >= N(v) || wcsncmp(v, L"\\\\?\\Volume{", 11))
    return FALSE;
  WCHAR *end = wcschr(v, L'}');
  if (!end)
    return FALSE;
  end[1] = 0;
  HANDLE h = CreateFileW(v, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                         OPEN_EXISTING, 0, NULL);
  if (h == BAD)
    return FALSE;
  VOLUME_DISK_EXTENTS ex = {0};
  BOOL ok = DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL, 0,
                            &ex, sizeof(ex), &n, NULL);
  CloseHandle(h);
  return ok && ex.NumberOfDiskExtents == 1 &&
         ex.Extents[0].DiskNumber != target.id;
}
static DWORD WINAPI worker(void *unused) {
  (void)unused;
  success = FALSE;
  status(L"操作未完成。");
  WCHAR self[1024] = {0};
  DWORD nch = GetModuleFileNameW(NULL, self, N(self));
  if (mode == 1)
    scan();
  else if (!nch || nch >= N(self) || !separateDisk(self) ||
           (*image && !separateDisk(image)))
    status(L"无法确认程序和镜像位于其他磁盘。请将它们放到本机内置盘后重试。");
  else if (mode == 2)
    flash();
  else if (mode == 3 && validate(TRUE)) {
    success = TRUE;
    status(L"还原完成，已创建 exFAT 数据分区。");
  }
  PostMessageW(win, DONE, 0, 0);
  return 0;
}
