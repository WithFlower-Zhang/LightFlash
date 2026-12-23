@echo off
cd /d "%~dp0"
if not defined ZIG set "ZIG=zig"
"%ZIG%" cc -target x86_64-windows-gnu -Os -Wall -s -Wl,--subsystem,windows main.c app.res -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -lwinhttp -lshell32 -o LightFlash.exe
exit /b %errorlevel%
