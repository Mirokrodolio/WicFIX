@echo off
rem Builds the picture tests only: uitest.exe (panel) and fronttest.exe (full screen pages, if there)
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
if not exist out\front mkdir out\front
if "%1"=="front" goto front
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. uitest.c /Foout\ /Feout\uitest.exe /link /NOLOGO kernel32.lib user32.lib d3d9.lib d3d10.lib gdiplus.lib || exit /b 1
if "%1"=="panel" exit /b 0
:front
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. fronttest.c ..\wskit.c ..\front.c /Foout\front\ /Feout\fronttest.exe /link /NOLOGO kernel32.lib user32.lib d3d9.lib d3d10.lib gdiplus.lib || exit /b 1
