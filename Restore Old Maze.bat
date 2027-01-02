@echo off
setlocal
title TRIALS - putting the old maze back
set "B=%~dp0"
set "P=%B%Unreal\ConcreteMaze"
set "C=%P%\Content\Maze"
set "BK=%B%scripts\backup_before_round"
set "OUT=%B%round_maze_removed"
set "UE=C:\Users\Sam\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
tasklist | find /i "UnrealEditor" >nul && (echo Close Unreal and the game first, then run this again. If it asks to save the level, choose Don't Save. & pause & exit /b 1)
for %%F in (Maze.umap M_ConcreteA.uasset M_ConcreteB.uasset M_MapClay.uasset SM_MapYard.uasset SM_DoorLeaf_L.uasset SM_DoorLeaf_R.uasset) do if not exist "%BK%\%%F" (echo The backup of %%F is missing. Nothing was changed. & pause & exit /b 1)
echo [1/3] Putting your old level back...
copy /y "%BK%\Maze.umap" "%C%\Maps\" >nul || goto bad
copy /y "%BK%\M_ConcreteA.uasset" "%C%\Materials\" >nul || goto bad
copy /y "%BK%\M_ConcreteB.uasset" "%C%\Materials\" >nul || goto bad
copy /y "%BK%\M_MapClay.uasset" "%C%\TwigHut\" >nul || goto bad
copy /y "%BK%\SM_MapYard.uasset" "%C%\TwigHut\" >nul || goto bad
copy /y "%BK%\SM_DoorLeaf_L.uasset" "%C%\Meshes\" >nul || goto bad
copy /y "%BK%\SM_DoorLeaf_R.uasset" "%C%\Meshes\" >nul || goto bad
echo [2/3] Taking the round maze out of the game...
for %%D in (Meshes Materials Overgrowth export scripts) do if not exist "%OUT%\%%D" mkdir "%OUT%\%%D"
for %%F in (SM_Broken_ SM_DoorPocket_ SM_Exit SM_Floor SM_Giant SM_HingePost_ SM_Kit_ SM_Moss_ SM_Plate_ SM_PlateCol_ SM_PlateTrack SM_SinkPit SM_SlidePocket_ SM_SlideTrack SM_Span_ SM_SwingHinge_) do move /y "%C%\Meshes\%%F*.uasset" "%OUT%\Meshes\" >nul 2>nul
for %%F in (M_ConcreteMoveA M_ConcreteMoveB M_ExitLight M_ExitSign M_Floor M_FloorMove M_MossTuft M_Overgrowth M_Slate M_SpanA M_SpanB M_SteelOld) do move /y "%C%\Materials\%%F.uasset" "%OUT%\Materials\" >nul 2>nul
move /y "%C%\Overgrowth\T_Overgrowth_*.uasset" "%OUT%\Overgrowth\" >nul 2>nul
for %%F in (SM_Broken_ SM_DoorPocket_ SM_Exit SM_Floor_ SM_HingePost_ SM_Plate_ SM_PlateCol_ SM_PlateTrack SM_SinkPit SM_SlidePocket_ SM_SlideTrack SM_SwingHinge_) do move /y "%B%export\ue\giant\%%F*.glb" "%OUT%\export\" >nul 2>nul
move /y "%B%export\ue\giant\round_parts_*.zip" "%OUT%\export\" >nul 2>nul
for %%F in (giant\meshes_round.json scene_round.json floor_plan.json) do move /y "%B%export\ue\%%F" "%OUT%\export\" >nul 2>nul
for %%F in (24_round_layout.py 25_plates_meshes.py 26_round_unreal.py 27_parts_meshes.py) do move /y "%B%scripts\%%F" "%OUT%\scripts\" >nul 2>nul
move /y "%B%Build Round Maze.bat" "%OUT%\" >nul 2>nul
echo [3/3] Building the old game code...
call "%B%scripts\build_editor.bat"
find "Result: Succeeded" "%B%scripts\build.log" >nul || (echo The level is back, but the code did not build. See scripts\build.log & pause & exit /b 1)
echo OLD MAZE BACK> "%B%scripts\restore.log"
echo Done. Your old maze is back. Opening it in Unreal...
start "" "%UE%" "%P%\ConcreteMaze.uproject"
exit /b 0
:bad
echo A file could not be copied. Close anything using the project and run this again.
pause
exit /b 1
