@echo off
rem Builds out\WicFix-Setup.exe. Run build.cmd first, the setup contains out\version.dll.
setlocal
cd /d "%~dp0"
set NET=%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319
if not exist ..\out\version.dll (echo out\version.dll is missing, run build.cmd first & exit /b 1)
set OUT=..\out\WicFix-Setup.exe
set DEF=
if "%1"=="test" (set OUT=..\out\WicFix-Setup-test.exe& set DEF=/define:TEST)
"%NET%\csc.exe" /nologo /target:winexe /platform:anycpu /optimize+ /utf8output /warnaserror- %DEF% /out:%OUT% /win32icon:wicfix.ico /win32manifest:app.manifest ^
 /reference:"%NET%\WPF\PresentationFramework.dll","%NET%\WPF\PresentationCore.dll","%NET%\WPF\WindowsBase.dll" ^
 /reference:System.Xaml.dll,System.Management.dll,System.Web.Extensions.dll ^
 /resource:..\out\version.dll,version.dll /resource:Window.xaml,Window.xaml /resource:wicfix.ico,wicfix.ico ^
 Program.cs Engine.cs Window.cs || exit /b 1
echo SETUP OK
