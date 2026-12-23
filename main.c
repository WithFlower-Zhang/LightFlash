#include "drive.c"
#include <winhttp.h>
#include <shellapi.h>
#define APP_VERSION L"1.1.0"
#define BUILD_DATE L"2026-12-23"
#define RELEASE_PAGE L"https://github.com/WithFlower-Zhang/LightFlash-the-image-write-tool/releases/latest"
enum {
  PICK = 10,
  REFRESH,
  FILTER,
  DEV,
  WRITE,
  STOP,
  RESET,
  PATHBOX,
  INFO,
  NOTICE,
  BAR,
  PERCENT,
  UPDATE,
  VERSION
};
static HWND ui[32];
static HFONT fonts[4];
static int dpi;
static HBRUSH white;
static volatile LONG updateBusy;
static WCHAR updateMessage[256];
#define UPDATE_DONE (WM_APP + 3)
#define S(x) MulDiv((x), dpi, 96)
#define BLUE RGB(28, 99, 215)
#define INK RGB(24, 41, 65)
#define GREY RGB(79, 98, 122)
static void add(int id, LPCWSTR cls, LPCWSTR text, DWORD style, int x, int y,
                int w, int h, int f) {
  HWND a = CreateWindowW(cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y),
                         S(w), S(h), win, (HMENU)(INT_PTR)id,
                         GetModuleHandleW(NULL), NULL);
  ui[id] = a;
  SendMessageW(a, WM_SETFONT, (WPARAM)fonts[f], 1);
}
static void button(int id, LPCWSTR t, int x, int y, int w, int h) {
  add(id, L"BUTTON", t, BS_OWNERDRAW | WS_TABSTOP, x, y, w, h, 1);
}
static void label(int id, LPCWSTR t, int x, int y, int w, int h, int f) {
  add(id, L"STATIC", t, SS_NOPREFIX, x, y, w, h, f);
}
static void layout(void) {
  int sz[] = {15, 16, 25, 13};
  for (int i = 0; i < 4; i++)
    fonts[i] = CreateFontW(-S(sz[i]), 0, 0, 0, i == 1 || i == 2 ? 600 : 400, 0,
                           0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                           L"Microsoft YaHei UI");
  label(1, L"轻写", 30, 18, 70, 38, 2);
  label(2, L"镜像写入工具    /    x64", 102, 29, 250, 23, 3);
  add(FILTER, L"BUTTON", L"过滤系统盘及受保护磁盘",
      WS_TABSTOP | BS_AUTOCHECKBOX, 414, 24, 194, 28, 0);
  SendMessageW(ui[FILTER], BM_SETCHECK, 1, 0);
  label(3, L"01    镜像文件", 30, 83, 200, 25, 1);
  add(PATHBOX, L"STATIC", L"请选择 ISO、IMG、RAW 或 DD 镜像",
      SS_PATHELLIPSIS | SS_CENTERIMAGE | SS_NOPREFIX, 30, 114, 451, 38, 0);
  button(PICK, L"选择镜像", 494, 114, 114, 38);
  label(4, L"02    目标磁盘", 30, 174, 200, 25, 1);
  add(DEV, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 30,
      209, 450, 240, 0);
  SendMessageW(ui[DEV], CB_SETITEMHEIGHT, -1, S(30));
  SendMessageW(ui[DEV], CB_SETDROPPEDWIDTH, S(580), 0);
  button(REFRESH, L"刷新磁盘", 494, 207, 114, 38);
  label(INFO, L"", 30, 255, 580, 24, 3);
  label(5, L"操作进度", 30, 303, 130, 25, 1);
  add(PERCENT, L"STATIC", L"0%", SS_RIGHT, 323, 303, 285, 25, 1);
  add(BAR, PROGRESS_CLASSW, L"", PBS_SMOOTH | PBS_MARQUEE, 30, 339, 578, 10, 0);
  SendMessageW(ui[BAR], PBM_SETRANGE32, 0, 1000);
  label(NOTICE, L"", 30, 360, 579, 46, 0);
  button(RESET, L"还原为普通 U 盘", 30, 417, 162, 44);
  button(STOP, L"停止写入", 330, 417, 115, 44);
  button(WRITE, L"开始写入", 458, 417, 150, 44);
  label(6, L"写入与还原都会清除目标盘上的数据，请先备份。", 30, 482, 390, 23,
        3);
  label(VERSION, L"v" APP_VERSION L"  ·  更新于 " BUILD_DATE, 270, 520, 190,
        24, 3);
  button(UPDATE, L"检查更新", 478, 512, 130, 38);
}
static BOOL versionNewer(const WCHAR *tag) {
  unsigned a=0,b=0,c=0,ca=0,cb=0,cc=0;
  if (*tag==L'v'||*tag==L'V') tag++;
  if (swscanf(tag,L"%u.%u.%u",&a,&b,&c)<2 || swscanf(APP_VERSION,L"%u.%u.%u",&ca,&cb,&cc)<2) return FALSE;
  return a!=ca ? a>ca : b!=cb ? b>cb : c>cc;
}
static DWORD WINAPI updateWorker(void *unused) {
  (void)unused;
  HINTERNET session=WinHttpOpen(L"LightFlash/" APP_VERSION,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
  HINTERNET conn=NULL,req=NULL;
  DWORD timeout=8000,statusCode=0,got=sizeof(statusCode),available=0,used=0;
  char body[65536]; BOOL ok=FALSE;
  wcscpy(updateMessage,L"检查更新失败，请检查网络或稍后重试。");
  if(!session)goto finish;
  WinHttpSetTimeouts(session,timeout,timeout,timeout,timeout);
  conn=WinHttpConnect(session,L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
  if(!conn)goto finish;
  req=WinHttpOpenRequest(conn,L"GET",L"/repos/WithFlower-Zhang/LightFlash-the-image-write-tool/releases/latest",NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
  if(!req)goto finish;
  if(!WinHttpAddRequestHeaders(req,L"Accept: application/vnd.github+json\r\nUser-Agent: LightFlash\r\n",(DWORD)-1L,WINHTTP_ADDREQ_FLAG_ADD)||!WinHttpSendRequest(req,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0)||!WinHttpReceiveResponse(req,NULL))goto finish;
  if(!WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&statusCode,&got,WINHTTP_NO_HEADER_INDEX))goto finish;
  if(statusCode==404){wcscpy(updateMessage,L"仓库无公开 Release，或仓库暂不可访问。");goto finish;}
  if(statusCode!=200)goto finish;
  while(WinHttpQueryDataAvailable(req,&available)&&available&&used+available<sizeof(body)-1){DWORD read=0;if(!WinHttpReadData(req,body+used,available,&read))goto finish;used+=read;}
  body[used]=0;
  const char *key=strstr(body,"\"tag_name\"");
  if(!key||(key=strchr(key,':'))==NULL||(key=strchr(key,'\"'))==NULL)goto finish;
  key++;const char *end=strchr(key,'\"');if(!end||end-key>63)goto finish;
  WCHAR tag[64]={0};for(int i=0;i<end-key;i++)tag[i]=(WCHAR)(unsigned char)key[i];
  if(versionNewer(tag))swprintf(updateMessage,N(updateMessage),L"发现新版本 %ls。点击“确定”打开 GitHub 下载页。",tag);
  else swprintf(updateMessage,N(updateMessage),L"当前已是最新版本 v" APP_VERSION L"。GitHub 最新版：%ls",tag);
  ok=TRUE;
finish:
  if(req)WinHttpCloseHandle(req);if(conn)WinHttpCloseHandle(conn);if(session)WinHttpCloseHandle(session);
  InterlockedExchange(&updateBusy,0);PostMessageW(win,UPDATE_DONE,ok,0);return 0;
}
static void checkUpdate(void){
  if(InterlockedCompareExchange(&updateBusy,1,0))return;
  SetWindowTextW(ui[NOTICE],L"正在连接 GitHub 检查最新 Release…");EnableWindow(ui[UPDATE],FALSE);
  HANDLE t=CreateThread(NULL,0,updateWorker,NULL,0,NULL);
  if(t)CloseHandle(t);else{InterlockedExchange(&updateBusy,0);EnableWindow(ui[UPDATE],TRUE);SetWindowTextW(ui[NOTICE],L"无法启动更新检查。");}
}
static Disk *selected(void) {
  int i = (int)SendMessageW(ui[DEV], CB_GETCURSEL, 0, 0);
  if (i < 0)
    return NULL;
  int k = (int)SendMessageW(ui[DEV], CB_GETITEMDATA, i, 0);
  return k >= 0 && k < count ? list + k : NULL;
}
static void controls(void) {
  Disk *d = mode ? NULL : selected();
  BOOL ok = d && d->allowed;
  for (int i = PICK; i <= DEV; i++)
    EnableWindow(ui[i], !mode);
  EnableWindow(ui[WRITE], ok && length && length <= d->size);
  EnableWindow(ui[RESET], ok);
  EnableWindow(ui[STOP], mode == 2 && !cancel);
  if (mode)
    return;
  WCHAR a[96] = L"镜像未选择", b[128] = L"请手动选择目标磁盘", line[256];
  if (length)
    swprintf(a, N(a), L"镜像 %.2f MiB", length / 1048576.);
  if (d)
    swprintf(b, N(b), L"容量 %.2f GiB    %ls", d->size / 1073741824.,
             !ok                ? L"禁止操作"
             : length > d->size ? L"镜像超出容量"
                                : L"");
  swprintf(line, N(line), L"%ls     /     %ls", a, b);
  SetWindowTextW(ui[INFO], line);
}
static void populate(void) {
  SendMessageW(ui[DEV], CB_RESETCONTENT, 0, 0);
  BOOL hide = SendMessageW(ui[FILTER], BM_GETCHECK, 0, 0);
  int available = 0;
  for (int i = 0; i < count; i++) {
    if (list[i].allowed)
      available++;
    else if (hide)
      continue;
    int j = (int)SendMessageW(ui[DEV], CB_ADDSTRING, 0, (LPARAM)list[i].label);
    if (j >= 0)
      SendMessageW(ui[DEV], CB_SETITEMDATA, j, i);
  }
  SetWindowTextW(
      ui[NOTICE],
      available ? L"请核对磁盘编号、型号和容量。"
                : L"未发现可写设备。请插入 USB 盘或存储卡，点击刷新磁盘。");
  controls();
}
static void progress(int value, int speed) {
  WCHAR text[100];
  if (speed >= 0)
    swprintf(text, N(text), L"%d MiB/s     ·     %.1f%%", speed, value / 10.);
  else
    swprintf(text, N(text), L"%d%%", value / 10);
  SetWindowTextW(ui[PERCENT], text);
  SendMessageW(ui[BAR], PBM_SETPOS, value, 0);
}
static void start(int op) {
  if (mode)
    return;
  if (op != 1) {
    Disk *d = selected();
    if (!d || !d->allowed || (op == 2 && (!length || length > d->size)))
      return;
    target = *d;
    WCHAR prompt[1800];
    swprintf(
        prompt, N(prompt),
        L"%ls\n\n%ls\n%ls\n\n目标盘上的所有分区和文件都可能丢失。确认继续吗？",
        target.label,
        op == 2 ? L"即将从磁盘起始位置写入镜像"
                : L"即将清空磁盘并创建一个全容量 exFAT 分区",
        op == 2 ? image : L"无法恢复旧文件或之前的分区布局。");
    if (MessageBoxW(win, prompt, L"请确认目标磁盘",
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
      return;
  }
  mode = op;
  cancel = 0;
  controls();
  progress(0, -1);
  SetWindowTextW(ui[NOTICE], op == 1 ? L"正在读取磁盘信息…"
                             : op == 2 ? L"正在核对设备并写入，请勿拔出。"
                                       : L"正在重建分区并格式化，请勿拔出。");
  LONG style = GetWindowLongW(ui[BAR], GWL_STYLE);
  SetWindowLongW(ui[BAR], GWL_STYLE,
                 op == 2 ? style & ~PBS_MARQUEE : style | PBS_MARQUEE);
  if (op != 2)
    SendMessageW(ui[BAR], PBM_SETMARQUEE, TRUE, 30);
  HANDLE t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
  if (t)
    CloseHandle(t);
  else {
    success = FALSE;
    status(L"无法启动任务。");
    PostMessageW(win, DONE, 0, 0);
  }
}
static void choose(void) {
  WCHAR path[1024] = {0};
  OPENFILENAMEW of = {sizeof(of)};
  of.hwndOwner = win;
  of.lpstrFile = path;
  of.nMaxFile = N(path);
  of.lpstrFilter = L"磁盘镜像 "
                   L"(*.iso;*.img;*.raw;*.dd;*.bin)\0*.iso;*.img;*.raw;*.dd;*."
                   L"bin\0所有文件\0*.*\0";
  of.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
  if (!GetOpenFileNameW(&of))
    return;
  WIN32_FILE_ATTRIBUTE_DATA a;
  if (!GetFileAttributesExW(path, GetFileExInfoStandard, &a) ||
      (!a.nFileSizeHigh && !a.nFileSizeLow)) {
    MessageBoxW(win, L"无法读取文件或文件为空。", L"轻写", MB_ICONERROR);
    return;
  }
  length = ((U64)a.nFileSizeHigh << 32) | a.nFileSizeLow;
  wcscpy(image, path);
  SetWindowTextW(ui[PATHBOX], image);
  progress(0, -1);
  controls();
  SetWindowTextW(ui[NOTICE], L"按原始字节写入，请确认镜像支持直接写盘。");
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
  case WM_CTLCOLORSTATIC:
  case WM_CTLCOLORBTN: {
    int i = GetDlgCtrlID((HWND)l);
    SetBkColor((HDC)w, RGB(255, 255, 255));
    SetTextColor((HDC)w, i == 1 || i == PERCENT ? BLUE
                         : i == 6               ? RGB(156, 83, 18)
                         : i == INFO || i == 2  ? GREY
                                                : INK);
    return (LRESULT)white;
  }
  case WM_DRAWITEM: {
    DRAWITEMSTRUCT *a = (void *)l;
    if (a->CtlType != ODT_BUTTON)
      break;
    BOOL off = a->itemState & ODS_DISABLED, main = a->CtlID == WRITE;
    HDC dc = a->hDC;
    RECT r = a->rcItem;
    FillRect(dc, &r, white);
    HBRUSH br =
        CreateSolidBrush(off                           ? RGB(239, 242, 246)
                         : a->itemState & ODS_SELECTED ? RGB(90, 142, 223)
                         : main                        ? BLUE
                                                       : RGB(228, 238, 254));
    HGDIOBJ old = SelectObject(dc, br),
            pen = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, 0, 0, r.right, r.bottom, S(14), S(14));
    SelectObject(dc, old);
    SelectObject(dc, pen);
    DeleteObject(br);
    WCHAR text[64];
    GetWindowTextW(a->hwndItem, text, N(text));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, off    ? RGB(145, 156, 170)
                     : main ? RGB(255, 255, 255)
                            : BLUE);
    DrawTextW(dc, text, -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    if (a->itemState & ODS_FOCUS) {
      InflateRect(&r, -4, -4);
      DrawFocusRect(dc, &r);
    }
    return TRUE;
  }
  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    for (int y = 65; y <= 290; y += 225) {
      RECT r = {S(30), S(y), S(608), S(y) + 1};
      FillRect(dc, &r, GetSysColorBrush(COLOR_3DFACE));
    }
    EndPaint(h, &ps);
    return 0;
  }
  case WM_COMMAND:
    if (mode) {
      if (LOWORD(w) == STOP && mode == 2) {
        InterlockedExchange(&cancel, 1);
        EnableWindow(ui[STOP], FALSE);
        SetWindowTextW(ui[NOTICE], L"正在等待当前数据块完成，请勿拔出。");
      }
      return 0;
    }
    switch (LOWORD(w)) {
    case PICK:
      choose();
      break;
    case FILTER:
      populate();
      break;
    case REFRESH:
      start(1);
      break;
    case DEV:
      if (HIWORD(w) == CBN_SELCHANGE) {
        controls();
        progress(0, -1);
        SetWindowTextW(ui[NOTICE], L"操作前请核对磁盘编号、型号和容量。");
      }
      break;
    case WRITE:
      start(2);
      break;
    case RESET:
      start(3);
      break;
    case UPDATE:
      checkUpdate();
      break;
    }
    return 0;
  case STEP:
    progress((int)w, (int)l);
    return 0;
  case UPDATE_DONE:
    EnableWindow(ui[UPDATE], TRUE);
    SetWindowTextW(ui[NOTICE], updateMessage);
    if (w && wcsstr(updateMessage, L"发现新版本")) {
      if (MessageBoxW(h, updateMessage, L"轻写更新",
                      MB_YESNO | MB_ICONINFORMATION) == IDYES)
        ShellExecuteW(h, L"open", RELEASE_PAGE, NULL, NULL, SW_SHOWNORMAL);
    }
    return 0;
  case DONE: {
    int op = mode;
    mode = 0;
    SendMessageW(ui[BAR], PBM_SETMARQUEE, FALSE, 0);
    SetWindowLongW(ui[BAR], GWL_STYLE,
                   GetWindowLongW(ui[BAR], GWL_STYLE) & ~PBS_MARQUEE);
    if (op == 1) {
      populate();
      progress(0, -1);
    } else {
      SendMessageW(ui[DEV], CB_SETCURSEL, -1, 0);
      controls();
      if (success)
        progress(1000, -1);
    }
    if (!success || op != 1)
      SetWindowTextW(ui[NOTICE], result);
    return 0;
  }
  case WM_CLOSE:
    if (mode) {
      MessageBoxW(h, L"请等待任务结束。写入时可先点击停止写入。", L"轻写",
                  MB_ICONINFORMATION);
      return 0;
    }
    DestroyWindow(h);
    return 0;
  case WM_DESTROY:
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
  (void)prev;
  (void)cmd;
  INITCOMMONCONTROLSEX ic = {sizeof(ic),
                             ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&ic);
  HDC dc = GetDC(NULL);
  dpi = GetDeviceCaps(dc, LOGPIXELSX);
  ReleaseDC(NULL, dc);
  white = GetStockObject(WHITE_BRUSH);
  WNDCLASSW wc = {0};
  wc.hInstance = inst;
  wc.hbrBackground = white;
  wc.lpszClassName = L"LightFlashWin";
  wc.lpfnWndProc = proc;
  wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
  wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(2));
  RegisterClassW(&wc);
  DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
  RECT r = {0, 0, S(638), S(560)};
  AdjustWindowRect(&r, style, FALSE);
  int x = r.right - r.left, y = r.bottom - r.top;
  win = CreateWindowW(wc.lpszClassName, L"轻写  ·  镜像写入工具", style,
                      (GetSystemMetrics(0) - x) / 2,
                      max(0, (GetSystemMetrics(1) - y) / 2), x, y, NULL, NULL,
                      inst, NULL);
  if (!win)
    return 1;
  layout();
  ShowWindow(win, show);
  start(1);
  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0) > 0) {
    if (!IsDialogMessageW(win, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  return 0;
}
