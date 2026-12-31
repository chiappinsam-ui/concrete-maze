import subprocess,os
import bpy; BL=bpy.app.binary_path
B='C:/Users/Sam/Documents/ConcreteMaze';D='C:/Users/Sam/Documents/ConcreteMaze/Unreal/ConcreteMaze';E='C:/Users/Sam/Epic Games/UE_5.9/Engine/'
bl=open(B+"/scripts/build.log","w")
r=subprocess.run(["cmd","/c",(E+"Build/BatchFiles/Build.bat").replace("/","\\"),"ConcreteMazeEditor","Win64","Development","-Project="+D+"/ConcreteMaze.uproject","-WaitMutex"],stdout=bl,stderr=subprocess.STDOUT,creationflags=0x08000000).returncode
bl.close()
X=E+"Binaries/Win64/UnrealEditor.exe"
if r==0:
    if os.path.exists(B+"/scripts/rebuild.flag"):
        subprocess.run([X,D+"/ConcreteMaze.uproject","-ExecutePythonScript="+B+"/scripts/7_unreal_build.py","-unattended","-nosplash","-abslog="+B+"/scripts/ue_build2.log"]); os.remove(B+"/scripts/rebuild.flag")

    if os.path.exists(B+"/scripts/chars.flag"):
        subprocess.run([X,D+"/ConcreteMaze.uproject","-ExecutePythonScript="+B+"/scripts/8_characters.py","-unattended","-nosplash","-abslog="+B+"/scripts/ue_chars.log"]); os.remove(B+"/scripts/chars.flag")
    if os.path.exists(B+"/scripts/extras.flag"):
        subprocess.run([X,D+"/ConcreteMaze.uproject","-ExecutePythonScript="+B+"/scripts/9_extras.py","-unattended","-nosplash","-abslog="+B+"/scripts/ue_extras.log"]); os.remove(B+"/scripts/extras.flag")
    if os.path.exists(B+"/scripts/jan.flag"):
        subprocess.run([X,D+"/ConcreteMaze.uproject","-ExecutePythonScript="+B+"/scripts/10_janitor.py","-unattended","-nosplash","-abslog="+B+"/scripts/ue_jan.log"]); os.remove(B+"/scripts/jan.flag")
    import sys
    for f in open(B+"/scripts/runs.txt").read().split():
        subprocess.run([X,D+"/ConcreteMaze.uproject","-game","-"+f,"-nosplash","-abslog="+B+"/scripts/run_"+f+".log"])

    if os.path.exists(B+"/scripts/botjan.flag"):
        os.remove(B+"/scripts/botjan.flag")
        for k in range(1): subprocess.run([X,D+"/ConcreteMaze.uproject","-game","-MazeBot","-Janitor","-nosplash","-abslog="+B+"/scripts/run_BotJan%d.log"%k])
    if os.path.exists(B+"/scripts/net.flag"):
        os.remove(B+"/scripts/net.flag"); subprocess.run([BL,"--background","--factory-startup","--python",B+"/scripts/nettest.py"],creationflags=0x08000000)
