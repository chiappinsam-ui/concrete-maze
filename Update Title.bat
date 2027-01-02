@echo off
setlocal
title TRIALS - repainting the title
set "B=%~dp0"
set "P=%B%Unreal\ConcreteMaze"
set "C=%P%\Content\Maze"
set "BK=%B%scripts\backup_before_bold_title"
set "LOG=%B%trials\title.log"
tasklist | find /i "UnrealEditor" >nul && (echo Close Unreal and the game first, then run this again. & pause & exit /b 1)
if not exist "%BK%" mkdir "%BK%"
for %%F in (Textures\T_TitlePaint Materials\M_TitlePaint Materials\MI_TitlePaint_0 Materials\MI_TitlePaint_1) do (
  if not exist "%BK%\%%~nxF.uasset" copy /y "%C%\%%F.uasset" "%BK%\" >nul || (echo Could not back up the old title. Nothing was changed. & pause & exit /b 1)
)
echo Repainting the title on the doors...
if exist "%LOG%" del "%LOG%"
"C:\Users\Sam\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "%P%\ConcreteMaze.uproject" -ExecutePythonScript="%B%trials\13_title_import.py" -unattended -nosplash -abslog="%LOG%"
find "TITLE DONE OK" "%LOG%" >nul || (echo Something went wrong. See trials\title.log & pause & exit /b 1)
echo Done. Starting the game...
call "%B%Play Maze.bat"
