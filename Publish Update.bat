@echo off
title TRIALS - publishing 1.3.3
echo Packaging, uploading the project and publishing 1.3.3. This takes a while. Leave Unreal closed.
"C:\Program Files\Blender Foundation\Blender 5.1\blender.exe" --background --factory-startup --python "%~dp0scripts\publish.py" -- 1.3.3
echo Finished. See scripts\publish.log
