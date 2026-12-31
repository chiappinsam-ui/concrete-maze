import subprocess,os
B='C:/Users/Sam/Documents/ConcreteMaze';D='C:/Users/Sam/Documents/ConcreteMaze/Unreal/ConcreteMaze';E='C:/Users/Sam/Epic Games/UE_5.9/Engine/'
bl=open(B+"/scripts/build.log","w")
r=subprocess.run(["cmd","/c",(E+"Build/BatchFiles/Build.bat").replace("/","\\"),"ConcreteMazeEditor","Win64","Development","-Project="+D+"/ConcreteMaze.uproject","-WaitMutex"],stdout=bl,stderr=subprocess.STDOUT,creationflags=0x08000000).returncode
bl.close()
X=E+"Binaries/Win64/UnrealEditor.exe"
if r==0:
    if os.path.exists(B+"/scripts/rebuild.flag"):
        subprocess.run([X,D+"/ConcreteMaze.uproject","-ExecutePythonScript="+B+"/scripts/7_unreal_build.py","-unattended","-nosplash","-abslog="+B+"/scripts/ue_build2.log"]); os.remove(B+"/scripts/rebuild.flag")
    subprocess.run([X,D+"/ConcreteMaze.uproject","-game","-MazeSelfTest","-nosplash","-abslog="+B+"/scripts/ue_test.log"])
    subprocess.run([X,D+"/ConcreteMaze.uproject","-game","-MazeBot","-nosplash","-abslog="+B+"/scripts/ue_bot.log"])
