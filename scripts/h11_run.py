# Male only: backs up, moves his finger joints to the real knuckles, exports him, then in one quiet moment swaps in the new hand code, builds, imports him and tests. Puts everything back if a step fails.
import bpy,subprocess,os,shutil,time,hashlib,sys
BL=bpy.app.binary_path; R='C:/Users/Sam/Documents/ConcreteMaze/'; C=R+'characters/'; S=R+'scripts/'; BK=C+'backup_before_knuckles/'; P=R+'Unreal/ConcreteMaze/'; U=P+'Content/Maze/Characters/Male/'; SRC=P+'Source/ConcreteMaze/'; E='C:/Users/Sam/Epic Games/UE_5.9/Engine/'; PJ=P+'ConcreteMaze.uproject'; F0=0x08000000; LOW=0x4000
BASE={'MazeBody.cpp':'89028c7cb76b37be52f221cde66b3259','MazeBody.h':'c87e3ec6d1b81fc90ffa79d53df67734'}; os.makedirs(BK+'Anims',exist_ok=True); os.makedirs(BK+'Source',exist_ok=True); t0=time.time()
log=open(S+'h11_run.log','w')
def say(*a): log.write(time.strftime('## %H:%M:%S ')+' '.join(map(str,a))+'\n'); log.flush()
def end(*a): say(*a); say('ALL DONE'); log.close(); sys.exit()
def keep(p,d):
    if not os.path.exists(d): shutil.copy2(p,d)
md=lambda p:hashlib.md5(open(p,'rb').read()).hexdigest()
def bl(f,sc,*a): log.flush(); r=subprocess.run([BL,'--background','--factory-startup',f,'--python-exit-code','3','--python',S+sc,'--',*a],stdout=log,stderr=subprocess.STDOUT,creationflags=F0|LOW).returncode; say(sc,a,'exit',r); return r==0
def busy(): return 'UnrealEditor' in subprocess.run(['tasklist'],capture_output=True,text=True,creationflags=F0).stdout
def gap():
    while busy():
        if time.time()-t0>7200: return False
        time.sleep(.2)
    return True
def build():
    for _ in range(80):
        if not gap(): return 9
        rc=subprocess.run(['cmd','/c',(E+'Build/BatchFiles/Build.bat').replace('/','\\'),'ConcreteMazeEditor','Win64','Development','-Project='+PJ,'-WaitMutex'],stdout=open(S+'h11_build.log','w'),stderr=subprocess.STDOUT,creationflags=F0).returncode; s=open(S+'h11_build.log',errors='ignore').read()
        if rc==0 or not any(w in s for w in('Live Coding','LNK1104','being used by another')): return rc
        time.sleep(1)
    return 9
def ue(lg,lim,*a):
    p=subprocess.Popen([E+'Binaries/Win64/UnrealEditor.exe',PJ,*a,'-nosplash','-RenderOffscreen','-abslog='+S+lg],creationflags=LOW)
    try: return p.wait(timeout=lim)
    except subprocess.TimeoutExpired: p.kill(); return 'timed out'
names=['SK_Hazmat_Male','SK_Hazmat_Male_FP','SK_Hazmat_Male_Skeleton','SK_Hazmat_Male_PhysicsAsset']; f=C+'male_hazmat_rigged.blend'; keep(f,BK+'male_hazmat_rigged.blend')
for k in names: keep(U+k+'.uasset',BK+k+'.uasset')
for x in os.listdir(U+'Anims'): keep(U+'Anims/'+x,BK+'Anims/'+x)
def back(assets,src):
    if assets:
        gap()
        for k in names: shutil.copyfile(BK+k+'.uasset',U+k+'.uasset')
        for x in os.listdir(BK+'Anims'): shutil.copyfile(BK+'Anims/'+x,U+'Anims/'+x)
    if src:
        for k in BASE: shutil.copyfile(BK+'Source/'+k,SRC+k); os.utime(SRC+k)
        say('old code built',build())
    shutil.copyfile(BK+'male_hazmat_rigged.blend',f); say('put everything back')
t=C+'male__new.blend'
if not(bl(BK+'male_hazmat_rigged.blend','h11_knuckles.py',t) and os.path.exists(t)): end('STOPPED at the rig')
os.replace(t,f)
if not bl(f,'h5_export.py','male'): back(0,0); end('STOPPED at the export')
say('BLENDER SIDE DONE, waiting for Unreal to be free')
if not gap(): back(0,0); end('gave up waiting')
for k,v in BASE.items():
    if md(SRC+k)!=v: back(0,0); end('somebody changed',k,'since, stopping')
for k in BASE: shutil.copyfile(SRC+k,BK+'Source/'+k); shutil.copyfile(S+'h11_new/'+k,SRC+k); os.utime(SRC+k)
rc=build(); say('built',rc)
if rc!=0: back(0,1); end('STOPPED at the build')
ok=False
for n in range(6):
    if not gap(): break
    x=ue('ue_knuckles.log',900,'-ExecutePythonScript='+S+'8d_arms.py','-unattended'); l=[q for q in open(S+'ue_knuckles.log',errors='ignore').read().split('\n') if 'ARMBUILD' in q]; ok=any('DONE OK' in q for q in l) and not any('saved' in q and 'False' in q for q in l) and any('anims saved 33 of 33' in q for q in l); say('import',n+1,'exit',x,'OK' if ok else 'PROBLEM')
    for q in l: log.write(q[:300]+'\n')
    if ok: break
if not ok: back(1,1); end('STOPPED at the import')
for x in('MazeBody','MazeGrip'):
    gap(); shutil.copyfile(S+'test_epic.tpl',S+'h11_epic.ini'); say('ran',x,ue('h11_'+x+'.log',900,'-game','-'+x,'-ResX=1280','-ResY=720','-ForceRes','-ExecCmds=t.MaxFPS 24','-GameUserSettingsINI='+S+'h11_epic.ini'))
end('FINISHED')
