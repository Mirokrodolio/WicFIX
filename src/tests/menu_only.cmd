@echo off
rem the menu (cheats.c): menutest and lantest only
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. menutest.c /Foout\ /Feout\menutest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. lantest.c /Foout\ /Feout\lantest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
pushd out
.\menutest.exe
.\lantest.exe
