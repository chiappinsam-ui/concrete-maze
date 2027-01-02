import subprocess,os
import bpy; BL=bpy.app.binary_path
import ctypes; ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(),0x4000)
B='C:/Users/Sam/Documents/ConcreteMaze';D='C:/Users/Sam/Documents/ConcreteMaze/Unreal/ConcreteMaze';E='C:/Users/Sam/Epic Games/UE_5.9/Engine/'
import time
for _try in range(900):
    bl=open(B+"/scripts/build.log","w")
    r=subprocess.run(["cmd","/c",(E+"Build/BatchFiles/Build.bat").replace("/","\\"),"ConcreteMazeEditor","Win64","Development","-Project="+D+"/ConcreteMaze.uproject","-WaitMutex"],stdout=bl,stderr=subprocess.STDOUT,creationflags=0x08000000).returncode
    bl.close()
    if r==0 or not any(w in open(B+"/scripts/build.log",errors="ignore").read() for w in ("Live Coding","LNK1104","being used by another")): break
    time.sleep(8)
X=E+"Binaries/Win64/UnrealEditor.exe"
def clear():
    """wait for any other copy of the editor or game to close, they lock files"""
    for _ in range(1500):
        o=subprocess.run(["tasklist","/FI","IMAGENAME eq UnrealEditor.exe"],capture_output=True,text=True,creationflags=0x08000000).stdout
        if "UnrealEditor.exe" not in o: return
        time.sleep(6)
def gaming(): t=subprocess.run(['tasklist'],capture_output=True,text=True,creationflags=0x08000000).stdout; return 'VALORANT-Win64' in t or 'osu!.exe' in t
QUIET=['-RenderOffscreen','-ResX=1280','-ResY=720','-ForceRes','-ExecCmds=t.MaxFPS 24'] if gaming() else []
if r==0:
    if os.path.exists(B+"/scripts/big.flag"):
        for _try in range(12):
            clear()
            subprocess.run([X,D+"/ConcreteMaze.uproject","-ExecutePythonScript="+B+"/scripts/44_glade_unreal.py","-unattended",*(["-RenderOffscreen"] if QUIET else []),"-nosplash","-abslog="+B+"/scripts/ue_big.log"])
            if "BIGBUILD DONE OK" in open(B+"/scripts/ue_big.log",errors="ignore").read(): break
            time.sleep(10)
        else: raise SystemExit("level not built")
        os.remove(B+"/scripts/big.flag")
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
        import shutil; shutil.copyfile(B+"/scripts/test_epic.tpl",B+"/scripts/test_epic.ini")
        if QUIET: _t=open(B+"/scripts/test_epic.ini").read().replace("FrameRateLimit=240.0","FrameRateLimit=24.0").replace("=2560","=1280").replace("=1440","=720"); open(B+"/scripts/test_epic.ini","w").write(_t)
        subprocess.run([X,D+"/ConcreteMaze.uproject","-game",*["-"+q for q in f.split("+")],"-nosplash",*QUIET,*(["-GameUserSettingsINI="+B+"/scripts/test_epic.ini"] if not os.path.exists(B+"/scripts/low.flag") else []),"-abslog="+B+"/scripts/run_"+f.replace("+","_")+".log"])

    if os.path.exists(B+"/scripts/botjan.flag"):
        os.remove(B+"/scripts/botjan.flag")
        for k in range(1): subprocess.run([X,D+"/ConcreteMaze.uproject","-game","-MazeBot","-Janitor","-nosplash","-abslog="+B+"/scripts/run_BotJan%d.log"%k])
    if os.path.exists(B+"/scripts/net.flag"):
        os.remove(B+"/scripts/net.flag"); subprocess.run([BL,"--background","--factory-startup","--python",B+"/scripts/nettest.py"],creationflags=0x08000000)

open(B+"/scripts/cycle.done","w").write(str(r))
