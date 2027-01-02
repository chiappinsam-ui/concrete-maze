
import subprocess,time,shutil
B='C:/Users/Sam/Documents/ConcreteMaze'; E='C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/'
for _ in range(200):
    if 'UnrealEditor.exe' not in subprocess.run(['tasklist','/FI','IMAGENAME eq UnrealEditor.exe'],capture_output=True,text=True,creationflags=0x08000000).stdout: break
    time.sleep(3)
shutil.copy(B+'/scripts/test_epic.tpl',B+'/scripts/test_epic.ini')
subprocess.run([E+'UnrealEditor.exe',B+'/Unreal/ConcreteMaze/ConcreteMaze.uproject','-MazeBot','-ExecCmds=py '+B+'/scripts/50_pie_fps.py','-nosplash','-unattended','-GameUserSettingsINI='+B+'/scripts/test_epic.ini','-abslog='+B+'/scripts/trace/pie.log'])
