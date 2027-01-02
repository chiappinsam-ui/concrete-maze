# waits for a gap, then runs the in-game body and torch-grip tests
import subprocess,time
B='C:/Users/Sam/Documents/ConcreteMaze'; S=B+'/scripts/'; L=open(S+'h9_test.log','w'); NW=dict(creationflags=0x08000000)
def say(*a): L.write(time.strftime('%H:%M:%S ')+' '.join(map(str,a))+'\n'); L.flush()
def busy(): return subprocess.run(['powershell','-NoProfile','-Command',"Get-CimInstance Win32_Process | ?{$_.Name -match 'UnrealEditor|dotnet' -and $_.CommandLine -match 'ConcreteMaze'} | %{ $_.ProcessId }"],capture_output=True,text=True,**NW).stdout.split()
def gap():
    t0=time.time(); free=0
    while time.time()-t0<1500:
        free=0 if busy() else free+1
        if free>=2: return True
        time.sleep(1)
say('waiting')
for x in('MazeBody','MazeGrip'):
    if not gap(): say('GAVE UP'); break
    say('run',x); p=subprocess.Popen(['C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe',B+'/Unreal/ConcreteMaze/ConcreteMaze.uproject','-game','-'+x,'-nosplash','-abslog='+S+'run_'+x+'.log'])
    try: say('exit',p.wait(timeout=600))
    except subprocess.TimeoutExpired: p.kill(); say('timed out')
say('DONE'); L.close()
