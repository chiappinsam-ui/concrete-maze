@echo off
setlocal
title TRIALS - what would be uploaded (nothing is sent)
set "B=%~dp0"
cd /d "%B%"
set "L=%B%scripts\upload_check.log"
set "PATH=%PATH%;C:\Program Files\Git\cmd;C:\Program Files\Git\bin;%LOCALAPPDATA%\Programs\Git\cmd"
echo STARTED > "%L%"
where git >> "%L%" 2>&1
git --version >> "%L%" 2>&1
git lfs version >> "%L%" 2>&1
git fetch origin >> "%L%" 2>&1
echo BRANCH >> "%L%"
git status -sb --untracked-files=all >> "%L%" 2>&1
echo RELEASES >> "%L%"
tools\gh\bin\gh.exe release list --repo chiappinsam-ui/concrete-maze >> "%L%" 2>&1
echo UNREAL >> "%L%"
tasklist | find /i "UnrealEditor" >> "%L%"
if exist "C:\Program Files\Blender Foundation\Blender 5.1\blender.exe" echo BLENDER OK >> "%L%"
echo ENDED >> "%L%"
