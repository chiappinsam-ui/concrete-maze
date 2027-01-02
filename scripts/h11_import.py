# second half of h11_run.py: imports him in a scratch copy of the project, where nothing else can lock the files, then swaps all the finished files in at once
import bpy,subprocess,os,shutil,time,json,re,sys,tempfile
R='C:/Users/Sam/Documents/ConcreteMaze/'; S=R+'scripts/'; P=R+'Unreal/ConcreteMaze/'; CH='Content/Maze/Characters/'; X=tempfile.gettempdir().replace('\\','/')+'/maze_import/'; E='C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe'; F0=0x08000000; LOW=0x4000; t0=time.time()
log=open(S+'h11_run2.log','w')
def say(*a): log.write(time.strftime('## %H:%M:%S ')+' '.join(map(str,a))+'\n'); log.flush()
def end(*a): say(*a); say('ALL DONE'); log.close(); sys.exit()
def busy(): return 'UnrealEditor' in subprocess.run(['tasklist'],capture_output=True,text=True,creationflags=F0).stdout
def ue(pj,lg,lim,*a):
    p=subprocess.Popen([E,pj,*a,'-nosplash','-RenderOffscreen','-abslog='+S+lg],creationflags=LOW)
    try: return p.wait(timeout=lim)
    except subprocess.TimeoutExpired: p.kill(); return 'timed out'
shutil.rmtree(X,ignore_errors=True); os.makedirs(X+'Config')
j=json.load(open(P+'ConcreteMaze.uproject')); j.pop('Modules'); j['Plugins']=[q for q in j['Plugins'] if q['Name'] in('PythonScriptPlugin','EditorScriptingUtilities')]; json.dump(j,open(X+'ConcreteMaze.uproject','w'))
c=open(P+'Config/DefaultEngine.ini').read(); i=c.index('[/Script/Engine.RendererSettings]'); k=c.index('[/Script/AndroidFileServerEditor'); open(X+'Config/DefaultEngine.ini','w').write(c[i:k])
shutil.copytree(P+CH+'Male',X+CH+'Male'); shutil.copytree(P+CH+'Materials',X+CH+'Materials'); say('scratch copy ready')
x=ue(X+'ConcreteMaze.uproject','ue_knuckles.log',1500,'-ExecutePythonScript='+S+'8d_arms.py','-unattended')
l=[q for q in open(S+'ue_knuckles.log',errors='ignore').read().split('\n') if 'ARMBUILD' in q]
for q in l: log.write(q[:260]+'\n')
if not(any('DONE OK' in q for q in l) and any('anims saved 33 of 33' in q for q in l) and not any('saved' in q and 'False' in q for q in l)): end('STOPPED at the import',x)
say('imported, waiting to swap the files in')
fs=[CH+'Male/'+n+'.uasset' for n in('SK_Hazmat_Male','SK_Hazmat_Male_FP','SK_Hazmat_Male_Skeleton')]+[CH+'Male/Anims/'+n for n in os.listdir(X+CH+'Male/Anims')]
for f in fs: shutil.copyfile(X+f,P+f+'.new')
def swap():
    done=[]
    try:
        for f in fs: os.replace(P+f,P+f+'.old'); done.append(f)
    except OSError:
        for f in done: os.replace(P+f+'.old',P+f)
        return False
    for f in fs: os.replace(P+f+'.new',P+f)
    for f in fs: os.remove(P+f+'.old')
    return True
ok=False
while time.time()-t0<9000 and not ok:
    if not busy(): ok=swap()
    if not ok: time.sleep(.1)
if not ok:
    for f in fs: os.remove(P+f+'.new')
    end('STOPPED, never got to swap')
say('SWAPPED IN',len(fs),'files'); shutil.rmtree(X,ignore_errors=True)
for x in('MazeBody','MazeGrip'):
    shutil.copyfile(S+'test_epic.tpl',S+'h11_epic.ini'); say('ran',x,ue(P+'ConcreteMaze.uproject','h11_'+x+'.log',900,'-game','-'+x,'-ResX=1280','-ResY=720','-ForceRes','-ExecCmds=t.MaxFPS 24','-GameUserSettingsINI='+S+'h11_epic.ini'))
end('FINISHED')
