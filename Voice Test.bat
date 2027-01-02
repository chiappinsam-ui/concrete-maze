@echo off
setlocal
title TRIALS - prox chat test
set "B=%~dp0"
set "T=%B%scripts\voice_test"
set "X=C:\Users\Sam\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
set "U=%B%Unreal\ConcreteMaze\ConcreteMaze.uproject"
set "W=-windowed -ResX=960 -ResY=540 -WinY=60 -nosplash -unattended"
tasklist | find /i "UnrealEditor" >nul && (echo Close Unreal and the game first, then run this again. & pause & exit /b 1)
del "%T%\*.log" "%T%\done.txt" 2>nul
echo [1/3] Building the new voice code...
call "%B%scripts\build_editor.bat"
find "Result: Succeeded" "%B%scripts\build.log" >nul || (echo The build failed. Tell Claude, the details are in scripts\build.log & pause & exit /b 1)
echo [2/3] Two copies of the game talking to each other. Takes about three minutes, leave them alone...
set "S1='%U%','-game','-MazeNet=host','-NetName=VoiceA','-NetWant=2','-NetRuns=1','-NetDelay=1.6'"
set "S2='%U%','-game','-MazeNet=join','-NetName=VoiceB','-NetFemale','-NetLag=60','-NetDelay=7','-VoiceRec=20,90'"
set "S3='-VoiceTone','-VoiceSay=%T%\say24.pcm','-windowed','-ResX=960','-ResY=540','-WinY=60','-nosplash','-unattended'"
powershell -NoProfile -Command "$a=Start-Process -PassThru '%X%' (%S1%,%S3%,'-WinX=40','-GameUserSettingsINI=%T%\VoiceA.ini','-abslog=%T%\VoiceA.log' | %%{$_}); Start-Sleep 12; $b=Start-Process -PassThru '%X%' (%S2%,%S3%,'-WinX=1020','-GameUserSettingsINI=%T%\VoiceB.ini','-abslog=%T%\VoiceB.log' | %%{$_}); for($i=0;$i -lt 200;$i++){Start-Sleep 1; if($a.HasExited -and $b.HasExited){break}; if(Select-String -Quiet -SimpleMatch 'VOICEREC done' '%T%\VoiceB.log' -ErrorAction SilentlyContinue){Start-Sleep 3;break}}; $a,$b | ?{-not $_.HasExited} | Stop-Process -Force"
echo.
echo [3/3] Now your own microphone. Press a key, then KEEP TALKING normally until the game window closes, about 20 seconds.
pause
start "" /wait "%X%" "%U%" -game -MazeVoiceTest %W% -WinX=40 "-GameUserSettingsINI=%T%\VoiceMic.ini" "-abslog=%T%\VoiceMic.log"
echo done> "%T%\done.txt"
echo.
echo Finished. Go back to Claude and say it's done.
pause
