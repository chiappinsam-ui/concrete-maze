@echo off
setlocal
title TRIALS - expanding
set "B=%~dp0"
set "P=%B%Unreal\ConcreteMaze"
set "UE=C:\Users\Sam\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor"
set "BK=%B%scripts\backup_before_giant"
tasklist | find /i "UnrealEditor" >nul && (echo Close Unreal and the game first, then run this again. & pause & exit /b 1)
if not exist "%BK%\Maze.umap" (
  copy /y "%P%\Content\Maze\Maps\Maze.umap" "%BK%\" >nul || (echo Could not back up the level. Nothing was changed. & pause & exit /b 1)
  copy /y "%P%\Content\Maze\TwigHut\SM_MapYard.uasset" "%BK%\" >nul
  copy /y "%P%\Content\Maze\Materials\M_Concrete?.uasset" "%BK%\" >nul
  copy /y "%P%\Content\Maze\Meshes\SM_DoorLeaf_?.uasset" "%BK%\" >nul
)
echo [1/2] Building the game code...
call "%B%scripts\build_editor.bat"
find "Result: Succeeded" "%B%scripts\build.log" >nul || (echo The build failed. See scripts\build.log & pause & exit /b 1)
echo [2/2] Building the giant maze. This can take a while the first time...
if exist "%B%scripts\ue_giant.log" del "%B%scripts\ue_giant.log"
"%UE%-Cmd.exe" "%P%\ConcreteMaze.uproject" -ExecutePythonScript="%B%scripts\16_expand_unreal.py" -unattended -nosplash -abslog="%B%scripts\ue_giant.log"
find "EXPAND DONE OK" "%B%scripts\ue_giant.log" >nul || (echo Something went wrong. See scripts\ue_giant.log & pause & exit /b 1)
echo Done. Starting the game...
call "%B%Play Maze.bat"
