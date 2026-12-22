@echo off
rem the memory guard (heapguard.c): only its own test
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
if not exist out\heap mkdir out\heap
cl /nologo /O2 /MT /W4 /wd4100 /wd4740 /wd4152 /wd4005 /utf-8 /D_CRT_SECURE_NO_WARNINGS /I .. heaptest.c /Foout\heap\ /Feout\heaptest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
.\out\heaptest.exe "E:\GOG\World in Conflict - Complete Edition\wic.exe"
