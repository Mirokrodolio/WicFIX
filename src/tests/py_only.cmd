@echo off
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. pytest.c gametexttest.c /Foout\ /Feout\pytest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO /STACK:0x200000 kernel32.lib user32.lib
.\out\pytest.exe interp "E:\GOG\World in Conflict - Complete Edition\wic.exe"
