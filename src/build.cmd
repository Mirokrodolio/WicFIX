@echo off
rem Builds version.dll (32-bit) with the MSVC 2022 Build Tools.
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
if not exist out mkdir out
rc /nologo /fo out\wicfix.res wicfix.rc || exit /b 1
cl /nologo /O2 /MT /W4 /wd4100 /utf-8 /LD wicfix.c heapguard.c cheats.c overlay.c mod_damage.c mod_units.c mod_limits.c mod_support.c mod_camera.c mod_unitboost.c mod_vision.c mod_ta.c mod_save.c settings.c pyrun.c gametext.c mapstart.c world.c mission.c survival.c editor.c share.c art.c wskit.c front.c coop.c costory.c cosame.c cocheat.c cocount.c coend.c cofilm.c cobrief.c comovie.c colobby.c net.c /Foout\ /Feout\version.dll out\wicfix.res /link /DEF:version.def /NOLOGO /MAP:out\version.map kernel32.lib user32.lib || exit /b 1
echo BUILD OK
