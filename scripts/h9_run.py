# backs up, then gives the male his new forearms, wrists and shoulders, and exports his meshes and animations
import bpy,subprocess,os,shutil
BL=bpy.app.binary_path; R='C:/Users/Sam/Documents/ConcreteMaze/'; C=R+'characters/'; S=R+'scripts/'; G='C:/Users/Sam/Skinwalker game/'; BK=C+'backup_before_arms/'; os.makedirs(BK+'Anims',exist_ok=True)
log=open(S+'h9_run.log','w')
def say(*a): log.write('## '+' '.join(map(str,a))+'\n'); log.flush()
def keep(p,d):
    if not os.path.exists(d): shutil.copy2(p,d)
def bl(f,sc,*a): log.flush(); r=subprocess.run([BL,'--background','--factory-startup',f,'--python-exit-code','3','--python',S+sc,'--',*a],stdout=log,stderr=subprocess.STDOUT,creationflags=0x08000000).returncode; say(sc,a,'exit',r); return r==0
f=C+'male_hazmat_rigged.blend'; b=BK+'male_hazmat_rigged.blend'; g=G+'a bloke finished.blend'; gb=G+'a bloke finished - wide shoulders.blend'; keep(f,b); keep(g,gb); U=R+'Unreal/ConcreteMaze/Content/Maze/Characters/Male/'
for k in('SK_Hazmat_Male','SK_Hazmat_Male_FP','SK_Hazmat_Male_Skeleton','SK_Hazmat_Male_PhysicsAsset'): keep(U+k+'.uasset',BK+k+'.uasset')
for x in os.listdir(U+'Anims'): keep(U+'Anims/'+x,BK+'Anims/'+x)
m=BK+'arm_map.npz'; t=C+'male__new.blend'; t2=G+'bloke__new.blend'
ok=bl(b,'h9_arms.py','rig',t,m) and os.path.exists(t) and bl(gb,'h9_arms.py','src',t2,m) and os.path.exists(t2)
if ok: os.replace(t,f); os.replace(t2,g); ok=bl(f,'h5_export.py','male')
say('ALL DONE' if ok else 'STOPPED'); log.close()
