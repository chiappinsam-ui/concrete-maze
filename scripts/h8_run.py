# backs up, adds finger joints to both rigged characters, exports the game meshes, builds the game, imports the meshes, runs the tests
import bpy,subprocess,os,shutil,sys
BL=bpy.app.binary_path; R='C:/Users/Sam/Documents/ConcreteMaze/'; C=R+'characters/'; S=R+'scripts/'; U=R+'Unreal/ConcreteMaze/'; E='C:/Users/Sam/Epic Games/UE_5.9/Engine/'; BK=C+'backup_before_fingers/'; os.makedirs(BK,exist_ok=True); NW=dict(creationflags=0x08000000)
log=open(S+'h8_run.log','w')
def say(*a): log.write('## '+' '.join(map(str,a))+'\n'); log.flush()
def keep(p):
    d=BK+os.path.basename(p)
    if not os.path.exists(d): shutil.copy2(p,d)
def bl(f,sc,*a): log.flush(); r=subprocess.run([BL,'--background','--factory-startup',f,'--python-exit-code','3','--python',S+sc,'--',*a],stdout=log,stderr=subprocess.STDOUT,**NW).returncode; say(sc,a,'exit',r); return r==0
def ue(*a): return subprocess.run([E+'Binaries/Win64/UnrealEditor.exe',U+'ConcreteMaze.uproject',*a]).returncode
ok=True
for n in('male','female'):
    T=n.title(); f=C+n+'_hazmat_rigged.blend'; keep(f)
    for k in('SK_Hazmat_%s','SK_Hazmat_%s_FP','SK_Hazmat_%s_Skeleton','SK_Hazmat_%s_PhysicsAsset'): keep(U+'Content/Maze/Characters/'+T+'/'+k%T+'.uasset')
    for k in('','_FP'): keep(C+'export/%s/SK_Hazmat_%s%s.fbx'%(n,T,k))
    t=C+n+'__new.blend'
    if ok and bl(BK+n+'_hazmat_rigged.blend','h8_fingers.py',t,C+'work/%s_fingers.json'%n) and os.path.exists(t): os.replace(t,f)
    else: ok=False
    ok=ok and bl(f,'h7_export_mesh.py',n)
if ok:
    with open(S+'build.log','w') as b: r=subprocess.run(['cmd','/c',(E+'Build/BatchFiles/Build.bat').replace('/','\\'),'ConcreteMazeEditor','Win64','Development','-Project='+U+'ConcreteMaze.uproject','-WaitMutex'],stdout=b,stderr=subprocess.STDOUT,**NW).returncode
    say('build',r); ok=r==0
if ok:
    ue('-ExecutePythonScript='+S+'8c_hands.py','-unattended','-nosplash','-abslog='+S+'ue_hands.log'); t=open(S+'ue_hands.log',errors='replace').read(); ok='HANDBUILD DONE OK' in t; say('import',ok); log.write('\n'.join(l for l in t.splitlines() if 'HANDBUILD' in l or 'Error:' in l)+'\n')
if ok:
    for x in('MazeGrip','MazeBody'): ue('-game','-'+x,'-nosplash','-abslog='+S+'run_'+x+'.log'); say('ran',x)
say('ALL DONE' if ok else 'STOPPED'); log.close()
