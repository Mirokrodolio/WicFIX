@echo off
rem Builds and runs the offline tests
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
if not exist out mkdir out
cl /nologo /O2 /MT /W3 /utf-8 /I .. wictest.c ..\heapguard.c ..\out\wicfix.res /Foout\ /Feout\wictest.exe /link /NOLOGO kernel32.lib user32.lib shell32.lib || exit /b 1
rem tab sorting of the TA module
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. suptest.c /Foout\ /Feout\suptest.exe /link /NOLOGO kernel32.lib user32.lib || exit /b 1
rem "all tactical aid" fill
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. supsynctest.c /Foout\ /Feout\supsynctest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
rem unit boost + damage taken
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. boosttest.c /Foout\ /Feout\boosttest.exe /link /NOLOGO /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
rem instant TA asm stubs
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. vistatest.c /Foout\ /Feout\vistatest.exe /link /NOLOGO /DYNAMICBASE:NO /BASE:0x10000000 kernel32.lib user32.lib || exit /b 1
rem quicksave/quickload
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. savetest.c /Foout\ /Feout\savetest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
rem LAN game against bots
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. lantest.c /Foout\ /Feout\lantest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
rem all unit types
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. alltest.c /Foout\ /Feout\alltest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
rem menu of 2.0
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. menutest.c /Foout\ /Feout\menutest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
rem renderer
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. uitest.c /Foout\ /Feout\uitest.exe /link /NOLOGO kernel32.lib user32.lib d3d9.lib d3d10.lib gdiplus.lib || exit /b 1
rem settings
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. settingstest.c ..\heapguard.c ..\out\wicfix.res /Foout\ /Feout\settingstest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
rem the next three map the real wic.exe
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. pytest.c gametexttest.c /Foout\ /Feout\pytest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO /STACK:0x200000 kernel32.lib user32.lib || exit /b 1
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. mapstarttest.c /Foout\ /Feout\mapstarttest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
cl /nologo /O2 /MT /W3 /utf-8 /D_CRT_SECURE_NO_WARNINGS /I .. worldtest.c /Foout\ /Feout\worldtest.exe /link /NOLOGO /DYNAMICBASE:NO /BASE:0x10000000 kernel32.lib user32.lib || exit /b 1
rem the mission editor with stand-ins
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. editortest.c ..\wskit.c /Foout\ /Feout\editortest.exe /link /NOLOGO kernel32.lib user32.lib || exit /b 1
rem mission codes
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. sharetest.c /Foout\ /Feout\sharetest.exe /link /NOLOGO kernel32.lib user32.lib shell32.lib ole32.lib || exit /b 1
rem co-op
if not exist out\coop mkdir out\coop
cl /nologo /O2 /MT /W4 /wd4100 /wd4740 /wd4152 /wd4005 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DFILM_CLOCK=Test_Clock /I .. cooptest.c ..\costory.c ..\cosame.c ..\cocheat.c ..\cocount.c ..\coend.c ..\cofilm.c ..\cobrief.c ..\comovie.c ..\mapstart.c /Foout\coop\ /Feout\cooptest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
cl /nologo /O2 /MT /W4 /wd4100 /wd4740 /wd4152 /wd4005 /utf-8 /D_CRT_SECURE_NO_WARNINGS /I .. heaptest.c /Foout\coop\ /Feout\heaptest.exe /link /NOLOGO /BASE:0x300000 /DYNAMICBASE:NO kernel32.lib user32.lib || exit /b 1
rem co-op lobby
if not exist out\lobby mkdir out\lobby
cl /nologo /O2 /MT /LD /W4 /wd4100 /wd4740 /wd4005 /utf-8 /I .. lobbypeer.c lobbymap.c lobbynet.c /Foout\lobby\ /Feout\lobby\peer1.dll /link /NOLOGO kernel32.lib user32.lib || exit /b 1
copy /y out\lobby\peer1.dll out\lobby\peer2.dll >nul
copy /y out\lobby\peer1.dll out\lobby\peer3.dll >nul
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. lobbytest.c /Foout\lobby\ /Feout\lobbytest.exe /link /NOLOGO kernel32.lib user32.lib || exit /b 1
rem co-op over the internet
if not exist out\net mkdir out\net
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /I .. nettest.c neta.c netb.c netc.c /Foout\net\ /Feout\nettest.exe /link /NOLOGO kernel32.lib user32.lib || exit /b 1
rem mission.c + survival.c
call ..\out\b20_M\build.cmd || exit /b 1
cd /d "%~dp0"
pushd out
.\lobbytest.exe part 1
.\lobbytest.exe part 2
.\lobbytest.exe part 3
.\lobbytest.exe part 4
.\lobbytest.exe part 5
.\nettest.exe part 1
.\nettest.exe part 2
.\nettest.exe part 3
.\nettest.exe part 4
.\nettest.exe part 5
.\nettest.exe part 6
.\editortest.exe
.\sharetest.exe part 0 6
.\sharetest.exe part 1 6
.\sharetest.exe part 2 6
.\sharetest.exe part 3 6
.\sharetest.exe part 4 6
.\sharetest.exe part 5 6
set "WIC=E:\GOG\World in Conflict - Complete Edition\wic.exe"
.\settingstest.exe
.\pytest.exe quote
if exist "%WIC%" .\pytest.exe interp "%WIC%"
if exist "%WIC%" .\pytest.exe text "%WIC%"
if exist "%WIC%" .\mapstarttest.exe all "%WIC%"
if exist "%WIC%" .\worldtest.exe "%WIC%"
if exist "%WIC%" .\cooptest.exe "%WIC%" coop\tanks.py
if exist "%WIC%" .\heaptest.exe "%WIC%"
.\wictest.exe docs UserData
.\wictest.exe docs "Q:\nope"
.\wictest.exe ini 0 ..\..\wicfix.ini
.\wictest.exe ini 1 ..\..\wicfix_de.ini
.\wictest.exe engine
.\suptest.exe
.\supsynctest.exe
.\boosttest.exe
.\vistatest.exe
.\savetest.exe
.\lantest.exe
.\alltest.exe
.\menutest.exe
rem all menu pages as text
.\menutest.exe dump 1 >menu_de.txt
.\menutest.exe dump 0 >menu_en.txt
rem menu language
for %%d in (langEN langDE langCODE langNONE langEMPTY) do (rmdir /s /q %%d 2>nul & mkdir %%d)
>langEN\goggame-1.info echo {	"languages" : ["de-DE"],	"language"         : "english",	"name" : "x" }
>langDE\goggame-1.info echo {"language":"German"}
>langCODE\goggame-2.info echo { "language" : "de-DE" }
>langNONE\goggame-3.info echo { "languages" : ["german"] }
.\wictest.exe lang langEN
.\wictest.exe lang langDE
.\wictest.exe lang langCODE
.\wictest.exe lang langNONE
.\wictest.exe lang langEMPTY
.\wictest.exe lang langEN de
.\wictest.exe lang langDE en
if exist "E:\GOG\World in Conflict - Complete Edition\goggame-1438332414.info" .\wictest.exe lang "E:\GOG\World in Conflict - Complete Edition"
for %%d in (langEN langDE langCODE langNONE langEMPTY) do rmdir /s /q %%d 2>nul
rmdir /s /q UserData 2>nul
del test.ini 2>nul
popd
