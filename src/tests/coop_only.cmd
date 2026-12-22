@echo off
rem co-op (coop.c): only its own test
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
if not exist out\coop mkdir out\coop
cl /nologo /O2 /MT /W4 /wd4100 /wd4740 /wd4152 /wd4005 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DFILM_CLOCK=Test_Clock /I .. cooptest.c ..\costory.c ..\cosame.c ..\cocheat.c ..\cocount.c ..\coend.c ..\cofilm.c ..\cobrief.c ..\comovie.c ..\mapstart.c /Foout\coop\ /Feout\cooptest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
.\out\cooptest.exe "E:\GOG\World in Conflict - Complete Edition\wic.exe" out\coop\tanks.py
rem the tank script on the game's interpreter needs the unpacked toolkit (local only): set PYO=<folder with serverimports.pyo ...>
