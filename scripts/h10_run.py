# backs up, moves the male's elbow joints, exports him, waits until nothing else has the maze open, imports him, runs the in-game body tests
import bpy,subprocess,os,shutil,time
BL=bpy.app.binary_path; R='C:/Users/Sam/Documents/ConcreteMaze/'; C=R+'characters/'; S=R+'scripts/'; BK=C+'backup_before_elbow/'; os.makedirs(BK+'Anims',exist_ok=True); NW=dict(creationflags=0x08000000); U=R+'Unreal/ConcreteMaze/Content/Maze/Characters/Male/'
E='C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe'; PJ=R+'Unreal/ConcreteMaze/ConcreteMaze.uproject'
log=open(S+'h10_run.log','w')
def say(*a): log.write(time.strftime('## %H:%M:%S ')+' '.join(map(str,a))+'\n'); log.flush()
def keep(p,d):
    if not os.path.exists(d): shutil.copy2(p,d)
def bl(f,sc,*a): log.flush(); r=subprocess.run([BL,'--background','--factory-startup',f,'--python-exit-code','3','--python',S+sc,'--',*a],stdout=log,stderr=subprocess.STDOUT,**NW).returncode; say(sc,a,'exit',r); return r==0
def busy():
    q="Get-CimInstance Win32_Process | ?{$_.ProcessId -ne %d -and $_.CommandLine -match 'ConcreteMaze' -and ($_.Name -match 'UnrealEditor|dotnet' -or ($_.Name -eq 'blender.exe' -and $_.CommandLine -match '--background'))} | %%{ $_.ProcessId }"%os.getpid()
    return subprocess.run(['powershell','-NoProfile','-Command',q],capture_output=True,text=True,**NW).stdout.split()
def gap():
    t0=time.time(); free=0
    while time.time()-t0<21600:
        free=0 if busy() else free+1
        if free>=2: return True
        time.sleep(1)
f=C+'male_hazmat_rigged.blend'; b=BK+'male_hazmat_rigged.blend'; keep(f,b); t=C+'male__new.blend'
for k in('SK_Hazmat_Male','SK_Hazmat_Male_FP','SK_Hazmat_Male_Skeleton','SK_Hazmat_Male_PhysicsAsset'): keep(U+k+'.uasset',BK+k+'.uasset')
for x in os.listdir(U+'Anims'): keep(U+'Anims/'+x,BK+'Anims/'+x)
ok=bl(b,'h10_elbow.py',t) and os.path.exists(t)
if ok: os.replace(t,f); ok=bl(f,'h5_export.py','male')
say('BLENDER SIDE DONE' if ok else 'STOPPED')
if ok and gap():
    say('importing'); r=subprocess.run([E,PJ,'-ExecutePythonScript='+S+'8d_arms.py','-unattended','-nosplash','-abslog='+S+'ue_elbow.log']).returncode; ok='ARMBUILD DONE OK' in open(S+'ue_elbow.log',errors='ignore').read(); say('import exit',r,'OK' if ok else 'PROBLEM')
    if ok:
        for x in('MazeBody','MazeGrip'):
            if gap():
                say('run',x); p=subprocess.Popen([E,PJ,'-game','-'+x,'-nosplash','-abslog='+S+'run_'+x+'.log'])
                try: say('exit',p.wait(timeout=600))
                except subprocess.TimeoutExpired: p.kill(); say('timed out')
say('ALL DONE'); log.close()
