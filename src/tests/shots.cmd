@echo off
rem pictures of the small window with the real pages (cheats.c, settings.c), without the game: tests\out\shots\*.png
rem shots.cmd [1 = German, 0 = English] ; bg.jpg (any screenshot) in that folder becomes the background
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>nul || exit /b 1
set O=out\shots
if not exist %O% mkdir %O%
cl /nologo /O2 /MT /W3 /utf-8 /D_CRT_SECURE_NO_WARNINGS /I .. framedump.c wfstubs.c ..\settings.c ..\out\wicfix.res /Fo%O%\ /Fe%O%\framedump.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib shell32.lib advapi32.lib gdi32.lib || exit /b 1
cl /nologo /O2 /MT /W3 /wd4100 /utf-8 /D_CRT_SECURE_NO_WARNINGS /I .. frameshot.c /Fo%O%\ /Fe%O%\frameshot.exe /link /NOLOGO kernel32.lib user32.lib d3d9.lib d3d10.lib gdiplus.lib || exit /b 1
cd %O%
set DE=%1
if "%DE%"=="" set DE=1
.\framedump.exe frames.bin %DE% || exit /b 1
.\frameshot.exe . frames.bin 1920 1080 || exit /b 1
