@echo off
rem only the editor test, quickly: et_only.cmd, then tests\out\editortest.exe map
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>nul || exit /b 1
cl /nologo /Od /Zi /MT /W4 /wd4100 /utf-8 /I .. editortest.c ..\wskit.c /Foout\ /Fdout\et.pdb /Feout\editortest.exe /link /NOLOGO kernel32.lib user32.lib || exit /b 1
echo ET OK
