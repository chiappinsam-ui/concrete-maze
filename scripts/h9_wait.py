# waits until nothing else has the maze open, then imports the male's new arms (gives up after 6 hours)
import subprocess,time,os
B='C:/Users/Sam/Documents/ConcreteMaze'; S=B+'/scripts/'; L=open(S+'h9_wait.log','w'); NW=dict(creationflags=0x08000000)
def say(*a): L.write(time.strftime('%H:%M:%S ')+' '.join(map(str,a))+'\n'); L.flush()
def busy(): return subprocess.run(['powershell','-NoProfile','-Command',"Get-CimInstance Win32_Process | ?{$_.Name -match 'UnrealEditor|dotnet' -and $_.CommandLine -match 'ConcreteMaze'} | %{ $_.ProcessId }"],capture_output=True,text=True,**NW).stdout.split()
t0=time.time(); free=0; say('waiting')
while time.time()-t0<21600:
    free=0 if busy() else free+1
    if free>=2: break
    time.sleep(1)
else: say('GAVE UP'); raise SystemExit
say('importing'); r=subprocess.run(['C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe',B+'/Unreal/ConcreteMaze/ConcreteMaze.uproject','-ExecutePythonScript='+S+'8d_arms.py','-unattended','-nosplash','-abslog='+S+'ue_arms.log']).returncode
t=open(S+'ue_arms.log',errors='ignore').read(); say('exit',r,'OK' if 'ARMBUILD DONE OK' in t else 'PROBLEM'); L.close()
