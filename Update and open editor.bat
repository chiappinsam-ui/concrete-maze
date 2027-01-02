@echo off
title Concrete Maze - update and open the editor
set "UE=C:\Users\Sam\Epic Games\UE_5.9\Engine"
set "PROJ=%~dp0Unreal\ConcreteMaze\ConcreteMaze.uproject"
:check
tasklist /FI "IMAGENAME eq UnrealEditor.exe" | find /I "UnrealEditor.exe" >nul
if not errorlevel 1 (
  echo Unreal is still open. Save your work, close it, then press a key here.
  pause >nul
  goto check
)
echo Building the latest code. This can take a few minutes...
call "%UE%\Build\BatchFiles\Build.bat" ConcreteMazeEditor Win64 Development -Project="%PROJ%" -WaitMutex
if errorlevel 1 (
  echo.
  echo The build failed. The red "error" lines above say why. Copy them to Claude.
  pause
  exit /b 1
)
start "" "%UE%\Binaries\Win64\UnrealEditor.exe" "%PROJ%"
