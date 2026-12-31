@echo off
call "C:\Users\Sam\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" ConcreteMazeEditor Win64 Development -Project="C:\Users\Sam\Documents\ConcreteMaze\Unreal\ConcreteMaze\ConcreteMaze.uproject" -WaitMutex > "C:\Users\Sam\Documents\ConcreteMaze\scripts\build.log" 2>&1
echo FINISHED %ERRORLEVEL% >> "C:\Users\Sam\Documents\ConcreteMaze\scripts\build.log"
