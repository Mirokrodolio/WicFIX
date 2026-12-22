@echo off
rem the co-op lobby (colobby.c): three copies of it talk over 127.0.0.1
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
if not exist out\lobby mkdir out\lobby
cl /nologo /O2 /MT /LD /W4 /wd4100 /wd4740 /wd4005 /utf-8 /I .. lobbypeer.c lobbymap.c lobbynet.c /Foout\lobby\ /Feout\lobby\peer1.dll /link /NOLOGO kernel32.lib user32.lib || exit /b 1
copy /y out\lobby\peer1.dll out\lobby\peer2.dll >nul
copy /y out\lobby\peer1.dll out\lobby\peer3.dll >nul
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. lobbytest.c /Foout\lobby\ /Feout\lobbytest.exe /link /NOLOGO kernel32.lib user32.lib || exit /b 1
if "%1"=="" .\out\lobbytest.exe
