# backs up, then adds the curved back + oxygen tank to every copy of the two hazmat characters and exports the game meshes
import bpy,sys,subprocess,os,shutil,json
BL=bpy.app.binary_path; B='C:/Users/Sam/Documents/ConcreteMaze/'; C=B+'characters/'; G='C:/Users/Sam/Skinwalker game/'; S=B+'scripts/'; BK=C+'backup_before_tank/'; os.makedirs(BK,exist_ok=True)
log=open(S+'h6_run.log','w')
def say(*a): log.write('## '+' '.join(map(str,a))+'\n'); log.flush()
def run(f,script,*a):
    log.flush(); r=subprocess.run([BL,'--background','--factory-startup',f,'--python-exit-code','3','--python',S+script,'--',*a],stdout=log,stderr=subprocess.STDOUT,creationflags=0x08000000).returncode; say(script,a,'exit',r); return r
ONLY=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['male','female']
jobs=[(G+'a bloke finished.blend',G+'a bloke finished - flat back.blend','male','src'),(G+'female hazmat finished v2.blend',G+'female hazmat finished v2 - flat back.blend','female','src')]
for n in('male','female'): jobs.append((C+n+'_hazmat_rigged.blend',BK+n+'_hazmat_rigged.blend',n,'rig'))
jobs=[j for j in jobs if j[2] in ONLY]
ok=True
for f,b,n,k in jobs:
    if not os.path.exists(b): shutil.copy2(f,b)
    t=f[:-6]+'__new.blend'; r=run(b,'h6_back_tank.py',n,k,t)
    if r==0 and os.path.exists(t): os.replace(t,f); say('updated',f,os.path.getsize(f))
    else: ok=False; say('FAILED',f)
if ok:
    NEW=dict(OX_Green=((.018,.105,.050),.36,0.),OX_White=((.62,.62,.58),.45,0.),OX_Brass=((.46,.30,.10),.32,.9),OX_Red=((.42,.018,.014),.42,0.),GM_Hose=((.012,.012,.0125),.5,0.))
    for n in ONLY:
        T=n.title()
        for k in('','_FP'):
            q=C+'export/%s/SK_Hazmat_%s%s.fbx'%(n,T,k); d=BK+os.path.basename(q)
            if not os.path.exists(d): shutil.copy2(q,d)
        j=C+'work/%s_rig.json'%n
        if not os.path.exists(BK+n+'_rig.json'): shutil.copy2(j,BK+n+'_rig.json')
        I=json.load(open(j))
        for k,(c,r,m) in NEW.items(): I['mats'][k]=dict(color=list(c),rough=r,metal=m,tex=None,emit=0.,alpha=1.,trans=0.,links={})
        json.dump(I,open(j,'w'))
        ok&=run(C+n+'_hazmat_rigged.blend','h7_export_mesh.py',n)==0
    U=B+'Unreal/ConcreteMaze/Content/Maze/Characters/'
    for T in('Male','Female'):
        for k in('SK_Hazmat_%s','SK_Hazmat_%s_FP','SK_Hazmat_%s_Skeleton','SK_Hazmat_%s_PhysicsAsset'):
            q=U+T+'/'+k%T+'.uasset'; d=BK+k%T+'.uasset'
            if not os.path.exists(d): shutil.copy2(q,d)
say('ALL DONE' if ok else 'STOPPED'); log.close()
