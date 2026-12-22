@echo off
rem only the test of the mission codes: st_only.cmd, then tests\out\sharetest.exe
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>nul || exit /b 1
cl /nologo /O2 /Zi /MT /W4 /wd4100 /utf-8 /I .. sharetest.c /Foout\ /Fdout\st.pdb /Feout\sharetest.exe /link /NOLOGO kernel32.lib user32.lib shell32.lib ole32.lib || exit /b 1
echo ST OK
