@echo off
setlocal
title TRIALS - building the house parts
set "B=%~dp0"
set "P=%B%Unreal\ConcreteMaze\ConcreteMaze.uproject"
set "UE=C:\Users\Sam\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor"
set "L=%B%scripts\house.log"
echo started > "%L%"
tasklist | find /i "UnrealEditor" >nul && (echo UNREAL IS OPEN >> "%L%" & echo Close Unreal and the game first, then run this again. & pause & exit /b 1)
echo [1/3] Building the game code...
call "%B%scripts\build_editor.bat"
find "Result: Succeeded" "%B%scripts\build.log" >nul || (echo CODE FAILED >> "%L%" & echo The build failed. See scripts\build.log & pause & exit /b 1)
echo CODE OK >> "%L%"
echo [2/3] Bringing in the models...
"%UE%-Cmd.exe" "%P%" -ExecutePythonScript="%B%scripts\60_build_unreal.py" -unattended -nosplash -abslog="%B%scripts\ue_house.log"
find "HOUSE DONE OK" "%B%scripts\ue_house.log" >nul || (echo MODELS FAILED >> "%L%" & echo Something went wrong. See scripts\ue_house.log & pause & exit /b 1)
echo MODELS OK >> "%L%"
echo [3/3] Trying it out in the game. It plays by itself and closes again...
"%UE%.exe" "%P%" -game -windowed -ResX=1600 -ResY=900 -WinX=60 -WinY=60 -nosplash -nosound -unattended -MazeBuild -abslog="%B%scripts\run_MazeBuild.log"
echo TEST ENDED >> "%L%"
echo Trying it with two players, out of sight. This takes about two minutes...
set "N=-windowed -ResX=960 -ResY=540 -nosplash -nosound -unattended -RenderOffscreen"
start "" "%UE%.exe" "%P%" -game -MazeBuildNet=host %N% -GameUserSettingsINI="%B%scripts\net_Sam2.ini" -abslog="%B%scripts\net_BuildHost.log"
"%UE%.exe" "%P%" -game -MazeBuildNet=join %N% -GameUserSettingsINI="%B%scripts\net_Kai3.ini" -abslog="%B%scripts\net_BuildJoin.log"
echo NET ENDED >> "%L%"
echo Done.
