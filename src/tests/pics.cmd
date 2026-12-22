@echo off
rem Pictures of the mission editor: pics.cmd, then tests\out\editpics.exe <folder with bg.jpg, otherwise empty> [scene | all] [W H]
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>nul || exit /b 1
if not exist out\pics mkdir out\pics
rc /nologo /i .. /fo out\pics\wicfix.res ..\wicfix.rc || exit /b 1
if "%1"=="ed" goto ed
cl /nologo /c /O2 /MT /W4 /wd4100 /utf-8 /I .. editpics.c ..\wskit.c ..\out\b20_E\real_mission.c ..\survival.c /Foout\pics\ || exit /b 1
cl /nologo /c /O2 /MT /W3 /utf-8 /DPy_Ready=Real_Ready /DPy_EvalStr=Real_EvalStr /DPy_EvalInt=Real_EvalInt ..\pyrun.c /Foout\pics\ || exit /b 1
cl /nologo /c /O2 /MT /W4 /wd4100 /utf-8 /DClip_Set=Real_Clip_Set /DClip_Get=Real_Clip_Get /DFolder_Open=Real_Folder_Open ..\share.c /Foout\pics\ || exit /b 1
:ed
cl /nologo /c /Od /Zi /Fdout\pics\et.pdb /MT /W3 /wd4100 /wd4505 /utf-8 /DREAL_MISSION /DPICS /I .. editortest.c /Foout\pics\ || exit /b 1
link /NOLOGO /DEBUG /OUT:out\editpics.exe out\pics\editpics.obj out\pics\wskit.obj out\pics\editortest.obj out\pics\share.obj out\pics\real_mission.obj out\pics\survival.obj out\pics\pyrun.obj out\pics\wicfix.res kernel32.lib user32.lib shell32.lib d3d9.lib d3d10.lib gdiplus.lib || exit /b 1
echo PICS OK
