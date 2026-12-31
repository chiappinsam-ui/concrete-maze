# Janitor: makes his clips on the rig, renders previews, exports mesh + clips for Unreal.
import bpy,math,json,os,sys
from mathutils import Matrix,Vector,Quaternion,Euler
J='C:/Users/Sam/Documents/ConcreteMaze/janitor/'; X=J+'export/'; os.makedirs(X,exist_ok=True); PV=J+'preview/'; os.makedirs(PV,exist_ok=True)
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['preview','export']
sc=bpy.context.scene; ar=bpy.data.objects['Armature']; ME=[bpy.data.objects['Janitor_Flesh'],bpy.data.objects['Janitor_Gear']]
S=Matrix.Scale(100,4); ar.data.transform(S); [m.data.transform(S) for m in ME]; FPS=30; sc.render.fps=FPS
REST={b.name:b.matrix_local.to_quaternion() for b in ar.data.bones}
pi=math.pi; sin,cos=math.sin,math.cos
def ss(a,b,x): t=min(1,max(0,(x-a)/(b-a))) if a!=b else float(x>=a); return t*t*(3-2*t)
def step(p,d,T,h):          # one foot or hand: (forward offset, lift); on the ground for the first d of the cycle
    p%=1.0
    if p<d: return -T/2+T*p/d,0.0
    u=(p-d)/(1-d); return T/2-T*ss(0,1,u),h*sin(pi*u)**.8
def nz(t,s): return sin(t*1.0+s)*.5+sin(t*2.3+s*2.1)*.3+sin(t*4.1+s*3.7)*.2
def tw(t,at,w=.10): return math.exp(-((t-at)/w)**2)   # a sudden twitch
FING=lambda side:[n%side for n in('index_0%d'+'%s','middle_0%d'+'%s','ring_0%d'+'%s','pinky_0%d'+'%s')] if 0 else None
def fingers(P,suf,a):       # curl (+) or spread (-) the fingers, degrees
    for f in('index','middle','ring','pinky'):
        for k,g in((2,1.0),(3,.7)):
            P.setdefault('%s_%02d%s'%(f,k,suf),[Vector(),Vector()])[1].x+=a*g
# each pose: bone -> [offset cm in the body's own space (x his left, y back, z up), rotation degrees about those axes]; +x rotation tips forward
def base(): return {}
def r(P,b,x=0,y=0,z=0): P.setdefault(b,[Vector(),Vector()]); P[b][1]+=Vector((x,y,z))
def m(P,b,x=0,y=0,z=0): P.setdefault(b,[Vector(),Vector()]); P[b][0]+=Vector((x,y,z))
def tongue(P,t,g=1):
    for i,b in enumerate(('tongue_01','tongue_02','tongue_03')): r(P,b,10*g*nz(t*1.3-i*.6,1),0,16*g*nz(t*1.7-i*.6,4))
def idle(t,T):
    P=base(); w=2*pi*t/T; br=sin(w*2); m(P,'pelvis',2.2*sin(w),0,-5+1.1*br); r(P,'pelvis',2,1.5*sin(w),2*sin(w)); r(P,'spine_01',3+1.0*br); r(P,'spine_02',4+1.6*br); r(P,'spine_03',4+1.6*br,2*sin(w+1))
    k=tw(t,1.55)-tw(t,1.72,.07)+tw(t,4.1,.08); r(P,'neck_01',2,4*sin(w),6*sin(w)); r(P,'neck_02',1.5*br,5*k,9*sin(w)+13*k); r(P,'head',-3,11*k+5*sin(w+.6),12*sin(w-.4)+10*k)
    m(P,'ctrl_hand_r',2*sin(w),3*sin(w+1),2.5*br-3); m(P,'ctrl_hand_fork_r',3*sin(w+2),2*sin(w),2*br); fingers(P,'_r',8*sin(w*2)+14*k); fingers(P,'_fork_r',10*sin(w*2+1)); fingers(P,'_back_l',12*sin(w*3)); fingers(P,'_gut',14*sin(w*4))
    m(P,'ctrl_backhand_l',4*sin(w+2),5*sin(w+1),5*sin(w*2)); r(P,'maw_l',0,0,6+5*br); r(P,'maw_r',0,0,-6-5*br); r(P,'gutarm_01',5*sin(w*2),0,7*sin(w)); tongue(P,w*2); return P
def walk(t,T):
    p=t/T; w=2*pi*p; P=base(); ST=175.0; d=.62; tr=d*ST
    for b,ph,sx in(('ctrl_foot_r',0.0,0),('ctrl_foot_l',.5,0)):
        y,z=step(p-ph,d,tr,13); m(P,b,sx,y+4,z); q=(p-ph)%1; r(P,b,-14*ss(.93,1,q)*1-14*(1-ss(0,.07,q))+34*(ss(.52,.66,q)-ss(.66,.92,q)))
    y,z=step(p-.10,.56,.56*ST,30); m(P,'ctrl_hand_l',8,y+14,z); 
    lurch=cos(w-.6); m(P,'pelvis',-5*sin(w+.2),0,-17-3.2*cos(2*w-.9)); r(P,'pelvis',7+2*cos(2*w),-4.5*sin(w),7*cos(w)); r(P,'spine_01',7,3*sin(w),-3*cos(w)); r(P,'spine_02',8+2*cos(2*w),4*sin(w),-4*cos(w)); r(P,'spine_03',8,3*sin(w),-5*cos(w)-6*lurch*.4)
    r(P,'neck_01',-5,-4*sin(w),5*cos(w)); r(P,'neck_02',-8+3*cos(2*w-1),8*sin(w-.5),5*cos(w)); r(P,'head',-12+3*cos(2*w-1.6),9*sin(w-.9),4*cos(w)+9*tw(p,.33,.03))
    m(P,'ctrl_hand_r',0,-12+14*sin(w),-10+6*cos(2*w)); m(P,'ctrl_hand_fork_r',4*sin(w),16*sin(w+.4)-8,-9+5*cos(2*w)); m(P,'ctrl_backhand_l',-14+6*sin(w),-26+10*cos(w),-30+8*sin(2*w)); fingers(P,'_r',9*sin(w)); fingers(P,'_fork_r',10*sin(w+1)); fingers(P,'_back_l',14*sin(2*w)); fingers(P,'_gut',10*sin(2*w)); r(P,'gutarm_01',6*sin(w),0,9*sin(2*w)); tongue(P,2*w,1.2); return P
RS=430.0
def run(t,T):
    p=t/T; w=2*pi*p; P=base(); bob=cos(w-2*pi*.12)
    # hips low, chest thrown forward, head up. Hands land first, then the boots are flung through behind them.
    m(P,'pelvis',2.5*sin(w),24-7*cos(w-.4),-37+6*sin(w*1-2.4)); r(P,'pelvis',47+6*cos(w-.7),0,4*sin(w)); r(P,'spine_01',2-3*cos(w-3.3),0,0); r(P,'spine_02',2-4*cos(w-3.5),0,-3*sin(w)); r(P,'spine_03',0-3*cos(w-3.6),3*sin(w),-4*sin(w))
    r(P,'neck_01',-19-5*bob,0,3*sin(w)); r(P,'neck_02',-19-6*bob,5*sin(w)); r(P,'head',-17-6*cos(w-1.3),7*sin(w-.5),5*sin(2*w))
    for b,ph,d,h,cx,cy,cz in(('ctrl_hand_l',.0,.31,52,16,-64,2),('ctrl_hand_r',.15,.30,44,4,-30,-112),('ctrl_hand_fork_r',.27,.28,38,10,-62,-26)):
        y,z=step(p-ph,d,d*RS,h); m(P,b,cx,y+cy,z+cz); q=(p-ph)%1; r(P,b,26*(ss(d*.6,d+.12,q)-ss(d+.14,.95,q)))
    fingers(P,'_l',10*sin(w)); fingers(P,'_r',12*sin(w-1)); fingers(P,'_fork_r',10*sin(w-2))
    for b,ph,cx in(('ctrl_foot_r',.55,-4),('ctrl_foot_l',.66,4)):
        d=.27; y,z=step(p-ph,d,d*RS,40); m(P,b,cx,y+16,z); q=(p-ph)%1; r(P,b,-16*(1-ss(0,.06,q))-16*ss(.92,1,q)+62*(ss(.18,.36,q)-ss(.45,.85,q)))
    m(P,'ctrl_backhand_l',-34+8*sin(w),-112+16*cos(w),-82+14*sin(w-1)); r(P,'ctrl_backhand_l',10,0,0); fingers(P,'_back_l',18*sin(2*w)); r(P,'maw_l',0,0,20+8*sin(w)); r(P,'maw_r',0,0,-20-8*sin(w)); fingers(P,'_gut',22*sin(2*w)); r(P,'gutarm_01',-20+14*sin(w),0,12*sin(2*w)); tongue(P,2*w,2.2); return P
def scream(t,T):
    P=base(); a=ss(0,.28,t)*(1-ss(1.55,T,t)); back=ss(0,.26,t)*(1-ss(.34,.5,t)); f=ss(.34,.52,t)*(1-ss(1.5,T,t)); sh=f*(sin(t*61)*.6+sin(t*97)*.4)
    m(P,'pelvis',0,10*back-16*f,-6*back-20*f); r(P,'pelvis',-7*back+12*f); r(P,'spine_01',-8*back+8*f); r(P,'spine_02',-10*back+9*f,0,sh); r(P,'spine_03',-12*back+8*f,1.5*sh,sh); r(P,'neck_01',-10*back-2*f,2*sh); r(P,'neck_02',-12*back-10*f,3*sh,2*sh); r(P,'head',-20*back-14*f+2*sh,16*back+4*sh,3*sh)
    m(P,'ctrl_hand_l',26*a,-10*f+30*back,95*a+4*sh); m(P,'ctrl_hand_r',-46*a,-10*f+16*back,38*a+4*sh); m(P,'ctrl_hand_fork_r',-34*a,-26*f,70*a+4*sh); m(P,'ctrl_backhand_l',28*a,-22*f+10*back,32*a+5*sh)
    for s in('_l','_r','_fork_r','_back_l','_gut'): fingers(P,s,-26*a+4*sh)
    r(P,'maw_l',0,0,38*f+12*back); r(P,'maw_r',0,0,-38*f-12*back); r(P,'gutarm_01',-24*f,0,6*sh); tongue(P,t*14,1+2*f); return P
def search(t,T):
    w=2*pi*t/T; P=base(); br=sin(w*3)
    look=-58*ss(.1,.35,t)+118*(ss(1.35,1.62,t))-60*ss(2.95,3.3,t); tilt=20*ss(.5,.75,t)-20*ss(1.2,1.4,t)-24*ss(1.95,2.15,t)+24*ss(2.7,2.95,t)
    m(P,'pelvis',look*.05,-3,-22+br); r(P,'pelvis',12,0,look*.10); r(P,'spine_01',8+br,0,look*.10); r(P,'spine_02',9+br,0,look*.12); r(P,'spine_03',8,0,look*.12); r(P,'neck_01',-2,tilt*.3,look*.16); r(P,'neck_02',-9,tilt*.4,look*.18); r(P,'head',-12,tilt*.6,look*.22)
    m(P,'ctrl_hand_r',look*.12,-14,-26+2*br); m(P,'ctrl_hand_fork_r',0,-14+look*.1,-18); m(P,'ctrl_hand_l',0,-10,0); m(P,'ctrl_backhand_l',-18+look*.25,-40,-34+3*br); fingers(P,'_r',12*sin(w*3)); fingers(P,'_fork_r',10*sin(w*2)); fingers(P,'_back_l',14*sin(w*4)); fingers(P,'_gut',14*sin(w*4)); r(P,'maw_l',0,0,8+6*br); r(P,'maw_r',0,0,-8-6*br); tongue(P,w*4,1.5); return P
def kill(t,T):
    P=base(); g=ss(0,.20,t); pull=ss(.75,1.0,t); sh=(sin(t*55)*.6+sin(t*83)*.4)*(g*.5+pull); 
    m(P,'pelvis',0,-8*g-14*pull,-24*g-4*pull); r(P,'pelvis',24*g+4*pull); r(P,'spine_01',9*g); r(P,'spine_02',9*g+3*pull,sh); r(P,'spine_03',7*g+3*pull,sh,sh); r(P,'neck_01',-12*g+4*pull,2*sh); r(P,'neck_02',-16*g+3*pull,3*sh,2*sh); r(P,'head',-22*g+2*sh,14*g-26*pull+4*sh,3*sh)
    m(P,'ctrl_hand_l',-34*g,-104*g+16*pull,112*g+3*sh); r(P,'ctrl_hand_l',0,0,-40*g); m(P,'ctrl_hand_r',18*g,-80*g+14*pull,14*g+3*sh); r(P,'ctrl_hand_r',0,0,30*g); m(P,'ctrl_hand_fork_r',52*g,-110*g+12*pull,46*g+3*sh); r(P,'ctrl_hand_fork_r',-50*g,0,30*g); m(P,'ctrl_backhand_l',-62*g,-124*g+10*pull,-46*g+3*sh)
    for s in('_l','_r','_fork_r','_back_l'): fingers(P,s,-24*g*(1-pull)+22*pull+3*sh)
    r(P,'maw_l',0,0,40*g); r(P,'maw_r',0,0,-40*g); r(P,'gutarm_01',-34*g,0,8*sh); fingers(P,'_gut',-20*g+8*sh); tongue(P,t*16,1+2.5*g); return P
CL={'Idle':(idle,6.0,1),'Walk':(walk,1.4,1),'Run':(run,.62,1),'Scream':(scream,1.8,0),'Search':(search,3.4,1),'Kill':(kill,1.9,0)}
def apply(P):
    for pb in ar.pose.bones:
        d=P.get(pb.name); pb.rotation_mode='QUATERNION'; L=REST[pb.name]
        if d is None: pb.location=(0,0,0); pb.rotation_quaternion=(1,0,0,0); continue
        # in the parent's resting frame, so numbers mean the same thing on every bone
        e=Euler([math.radians(v) for v in d[1]],'XYZ').to_quaternion(); pb.rotation_quaternion=L.inverted()@e@L; pb.location=L.inverted()@d[0]
info={}
ar.animation_data_create()
for n,(fn,T,lp) in CL.items():
    N=round(T*FPS*2)  # 60 fps
    act=bpy.data.actions.new('A_Jan_'+n); act.use_fake_user=True; ar.animation_data.action=act; prev={}
    for f in range(N+1):
        apply(fn(0.0 if lp and f==N else f/(FPS*2),T))
        for pb in ar.pose.bones:
            q=pb.rotation_quaternion
            if pb.name in prev and q.dot(prev[pb.name])<0: pb.rotation_quaternion=-q
            prev[pb.name]=pb.rotation_quaternion.copy(); pb.keyframe_insert('rotation_quaternion',frame=f); pb.keyframe_insert('location',frame=f)
    info[n]={'frames':N+1,'len':N/60}
sc.render.fps=60
if 'preview' in args:
    dg=None
    for o in list(bpy.data.objects):
        if o.name.startswith('Set_') or o.type=='CAMERA': bpy.data.objects.remove(o)
    sc.world=sc.world or bpy.data.worlds.new('w')
    cd=bpy.data.cameras.new('c'); cam=bpy.data.objects.new('c',cd); sc.collection.objects.link(cam); sc.camera=cam; cd.lens=40; cd.clip_end=99999; cd.clip_start=1
    fl=bpy.data.meshes.new('f'); fl.from_pydata([(-900,-900,0),(900,-900,0),(900,900,0),(-900,900,0)],[],[(0,1,2,3)]); fo=bpy.data.objects.new('f',fl); sc.collection.objects.link(fo)
    sc.render.engine='BLENDER_WORKBENCH'; sh=sc.display.shading; sh.light='STUDIO'; sh.color_type='TEXTURE'; sh.show_shadows=True; sh.show_cavity=True; sc.render.resolution_x=sc.render.resolution_y=420; sc.render.resolution_percentage=100; sc.render.image_settings.file_format='JPEG'
    sc.view_settings.view_transform='Standard'
    for n,(fn,T,lp) in CL.items():
        ar.animation_data.action=bpy.data.actions['A_Jan_'+n]; N=info[n]['frames']-1
        for k in range(6):
            sc.frame_set(round(N*k/6)); a=math.radians(-62 if n!='Kill' else -40); tgt=Vector((0,-60,120)); cam.location=tgt+Vector((sin(a)*-640,-cos(a)*640,70)); cam.rotation_euler=(tgt-cam.location).to_track_quat('-Z','Y').to_euler(); sc.render.filepath=PV+'%s_%d.jpg'%(n,k); bpy.ops.render.render(write_still=True)
            low=min((me.evaluated_get(bpy.context.evaluated_depsgraph_get()).matrix_world@Vector(v)).z for me in ME[:0] for v in me.bound_box) if 0 else 0
        # numbers: how low do hands and soles go, and is the reach real
        out=[]
        for k in range(12):
            sc.frame_set(round(N*k/12)); pb=ar.pose.bones; q=[(pb[b].head-pb[c].head).length for b,c in(('hand_l','ctrl_hand_l'),('hand_r','ctrl_hand_r'),('hand_fork_r','ctrl_hand_fork_r'),('foot_l','ctrl_foot_l'),('foot_r','ctrl_foot_r'),('backhand_l','ctrl_backhand_l'))]; tips=[min(pb['%s_03%s'%(f,s)].tail.z for f in('index','middle','ring','pinky')) for s in('_l','_r','_fork_r')]; out.append([round(v) for v in q]+['|']+[round(v) for v in tips]+['|',round(pb['head'].head.y),round(pb['head'].head.z)])
        info[n]['miss']=out
if 'export' in args:
    for o in bpy.data.objects: o.select_set(False)
    sc.unit_settings.system='METRIC'; sc.unit_settings.scale_length=.01
    def ex(path,obs,anim):
        bpy.ops.object.select_all(action='DESELECT'); [o.select_set(True) for o in obs]; bpy.context.view_layer.objects.active=ar
        bpy.ops.export_scene.fbx(filepath=path,use_selection=True,object_types={'ARMATURE'} if anim else {'ARMATURE','MESH'},use_armature_deform_only=True,add_leaf_bones=False,bake_anim=anim,bake_anim_use_all_bones=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,bake_anim_force_startend_keying=True,bake_anim_simplify_factor=0,mesh_smooth_type='FACE',use_mesh_modifiers=False,path_mode='STRIP')
    for n in CL: ar.animation_data.action=bpy.data.actions['A_Jan_'+n]; sc.frame_start=0; sc.frame_end=info[n]['frames']-1; sc.frame_set(0); ex(X+'A_Jan_%s.fbx'%n,[ar],True)
    ar.animation_data.action=None; apply({}); bpy.context.view_layer.update(); ex(X+'SK_Janitor.fbx',[ar]+ME,False)
json.dump(info,open(J+'anims.json','w')); print('## JAN DONE')
