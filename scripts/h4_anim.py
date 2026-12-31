
import bpy,sys,math,json,os,numpy as np
from mathutils import Vector,Matrix,Quaternion
n=sys.argv[sys.argv.index('--')+1]; F=n=='female'; B='C:/Users/Sam/Documents/ConcreteMaze/characters/'
sc=bpy.context.scene; ar=next(o for o in bpy.data.objects if o.type=='ARMATURE'); sc.render.fps=60
R=json.load(open(B+'work/%s_rig.json'%n)); J={k:(Vector(v[0]),Vector(v[1]),v[2]) for k,v in R['joints'].items()}; ORD=list(J); r=math.radians
def Rx(a): return Matrix.Rotation(r(a),3,'X')
def Ry(a): return Matrix.Rotation(r(a),3,'Y')
def Rz(a): return Matrix.Rotation(r(a),3,'Z')
def ax(v,a): return Matrix.Rotation(r(a),3,v)
def sl(a,b,t): return a.to_quaternion().slerp(b.to_quaternion(),t).to_matrix()
ss=lambda t:(lambda t:t*t*(3-2*t))(min(1,max(0,t)))
def curve(keys,t,m0=None,m1=None):   # cubic through (time,value) keys
    T=[k[0] for k in keys]; V=[k[1] for k in keys]; N=len(T); i=max(0,min(N-2,next((j for j in range(N-1) if t<=T[j+1]),N-2))); h=T[i+1]-T[i]; u=(t-T[i])/h
    def m(j):
        if j==0: return m0 if m0 is not None else (V[1]-V[0])/(T[1]-T[0])
        if j==N-1: return m1 if m1 is not None else (V[-1]-V[-2])/(T[-1]-T[-2])
        return (V[j+1]-V[j-1])/(T[j+1]-T[j-1])
    return V[i]*(2*u**3-3*u*u+1)+m(i)*h*(u**3-2*u*u+u)+V[i+1]*(-2*u**3+3*u*u)+m(i+1)*h*(u**3-u*u)
L1=(J['thigh_r'][1]-J['thigh_r'][0]).length; L2=(J['calf_r'][1]-J['calf_r'][0]).length; LL=L1+L2
ANK=J['foot_r'][0]; BALL=J['ball_r'][0]; dAB=Vector((0,ANK.y-BALL.y,ANK.z-BALL.z)); HEEL=Vector((0,ANK.y-.075,0)); dAH=Vector((0,ANK.y-HEEL.y,ANK.z)); HIP=J['thigh_r'][0]; PEL=J['pelvis'][0]
REST={b.name:b.matrix_local.to_3x3() for b in ar.data.bones}
def frame(d,nm): d=d.normalized(); nm=(nm-d*nm.dot(d)).normalized(); return Matrix((d,nm,d.cross(nm))).transposed()
def solve(P):
    """P: pelvis pos/rot, chest rot, head rot, feet {q:(ankle,yaw,pitch,toe)}, arms {q:dict}. -> world rotation delta + head position for every bone"""
    G={'root':Matrix.Identity(3)}; X={'root':Vector((0,0,0))}
    G['pelvis']=P['pr']; X['pelvis']=P['pp']
    def place(k): p=J[k][2]; X[k]=X[p]+G[p]@(J[k][0]-J[p][0])
    for k,t in(('spine_01',.3),('spine_02',.65),('spine_03',1)): place(k); G[k]=sl(P['pr'],P['cr'],t)
    place('neck_01'); G['neck_01']=sl(P['cr'],P['hr'],.5); place('head'); G['head']=P['hr']; over=0
    for s,q in((1,'r'),(-1,'l')):
        a=P['arms'][q]; k='clavicle_'+q; place(k); G[k]=P['cr']@Rz(s*a.get('clz',0))@Ry(-s*a.get('cly',0))
        u=(J['upperarm_'+q][1]-J['upperarm_'+q][0]).normalized(); k='upperarm_'+q; place(k); G[k]=G['clavicle_'+q]@Rz(s*a.get('inn',0))@Rx(a['sw'])@Ry(s*a['add'])
        k='lowerarm_'+q; place(k); f=(J[k][1]-J[k][0]).normalized(); G[k]=G['upperarm_'+q]@ax(f.cross(Vector((0,1,0))).normalized(),a['el'])@ax(f,s*a.get('pro',0))
        k='hand_'+q; place(k); h=(J[k][1]-J[k][0]).normalized(); y=Vector((0,1,0)); y=(y-h*y.dot(h)).normalized(); G[k]=G['lowerarm_'+q]@ax(y,s*a.get('wr',6))
        for i,m in((1,1),(2,1.15)): k='fingers_0%d_%s'%(i,q); place(k); G[k]=G[J[k][2]]@ax(y,s*a['curl']*m)
        k='thumb_01_'+q; place(k); G[k]=G['hand_'+q]@ax(h,-s*a['curl']*.35)@ax(y,s*a['curl']*.25)
        A,yaw,pit,toe=P['feet'][q]; k='thigh_'+q; place(k); H=X[k]; v=A-H; D=v.length; over=max(over,D-LL*.995); D=min(D,LL*.995); D=max(D,LL*.3); v=v.normalized(); nm=Rz(yaw-s*P.get('kn',3))@Vector((1,0,0)); nm=(nm-v*nm.dot(v)).normalized()
        c=(L1*L1+D*D-L2*L2)/(2*L1*D); al=math.acos(max(-1,min(1,c))); td=Matrix.Rotation(al,3,nm)@v; K=H+td*L1; cd=((H+v*D)-K).normalized()
        for k,d in(('thigh_'+q,td),('calf_'+q,cd)): rd=J[k][1]-J[k][0]; G[k]=frame(d,nm)@frame(rd,Vector((1,0,0))).transposed()
        place('calf_'+q); place('foot_'+q); G['foot_'+q]=Rz(yaw)@Rx(pit); place('ball_'+q); G['ball_'+q]=G['foot_'+q]@Rx(toe)
    P['over']=over; return G,X
def write(name,poses,loop):
    act=bpy.data.actions.new(name); ar.animation_data_create(); ar.animation_data.action=act; N=len(poses); data={k:[] for k in ORD}; prev={}
    for P in poses:
        G,X=solve(P); M={k:Matrix.Translation(X[k])@(G[k]@REST[k]).to_4x4() for k in ORD}
        for k in ORD:
            p=J[k][2]; rl=(Matrix.Translation(J[p][0])@REST[p].to_4x4()).inverted()@(Matrix.Translation(J[k][0])@REST[k].to_4x4()) if p else Matrix.Translation(J[k][0])@REST[k].to_4x4()
            b=rl.inverted()@((M[p].inverted()@M[k]) if p else M[k]); q=b.to_quaternion()
            if k in prev and prev[k].dot(q)<0: q.negate()
            prev[k]=q; data[k].append((*q,*b.to_translation()))
    for k in ORD:
        ar.pose.bones[k].rotation_mode='QUATERNION'; a=np.array(data[k])
        for i in range(7 if k=='pelvis' else 4):
            fc=act.fcurve_ensure_for_datablock(ar,'pose.bones["%s"].%s'%(k,'rotation_quaternion' if i<4 else 'location'),index=i if i<4 else i-4); fc.keyframe_points.add(N); c=np.empty(N*2); c[0::2]=np.arange(N); c[1::2]=a[:,i]; fc.keyframe_points.foreach_set('co',c); fc.keyframe_points.foreach_set('interpolation',[1]*N); fc.update()
    act.use_fake_user=True; INFO[name]['frames']=N; INFO[name]['loop']=loop; print('##',n,name,N,'overreach mm',round(max(P['over'] for P in poses)*1000,1),flush=True)
INFO={}; k_=.95 if F else 1.0; AD=36 if F else 24
C=lambda p:math.cos(2*math.pi*p)
# speed m/s, stride m (two steps), duty, front share of contact, hip height drop, bob, lateral, lean, pelvis/chest twist, arm mid/amp, elbow mid/amp, curl
GA=dict(
 Walk  =dict(v=1.5,D=.94,du=.56,fr=.46,dz=.0,bob=-.010,w=.085,sway=.026,lean=3,pt=5,ct=5,am=-5,aa=19,em=20,ea=9,cu=24,sp=[(0,18),(.18,0),(.46,0),(1,-56)],sw=[(.3,-.20,.20),(.6,.07,.15),(.85,.26,.155)],fp=[(0,-56),(.3,-38),(.6,-4),(.85,13),(1,18)]),
 Jog   =dict(v=4.8,D=3.20,du=.215,fr=.43,dz=.055,bob=.030,w=.068,sway=.012,lean=9,pt=8,ct=11,am=-14,aa=40,em=82,ea=14,cu=48,sp=[(0,5),(.2,0),(.42,0),(1,-50)],sw=[(.28,-.42,.42),(.54,-.03,.37),(.8,.37,.27)],fp=[(0,-50),(.28,-84),(.54,-44),(.8,-4),(1,5)]),
 Sprint=dict(v=7.6,D=3.90,du=.168,fr=.40,dz=.060,bob=.026,w=.052,sway=.008,lean=18,pt=11,ct=14,am=-10,aa=58,em=88,ea=20,cu=42,sp=[(0,-4),(.2,0),(.36,0),(1,-56)],sw=[(.26,-.46,.52),(.52,.02,.50),(.78,.44,.38)],fp=[(0,-56),(.26,-96),(.52,-52),(.78,-6),(1,-4)]),
 Crouch=dict(v=2.3,D=1.44,du=.43,fr=.52,dz=.30,bob=.010,w=.115,sway=.018,lean=44,pt=6,ct=6,am=22,aa=20,em=62,ea=8,cu=30,sp=[(0,8),(.18,0),(.55,0),(1,-40)],sw=[(.3,-.22,.24),(.6,.10,.21),(.85,.32,.17)],fp=[(0,-40),(.3,-38),(.6,-12),(.85,6),(1,8)]))
def gait(kind,th):
    g=dict(GA[kind]); back=abs(th)>90; psi=(th-math.copysign(180,th))*.7 if back else th*.7; side=abs(math.sin(r(th)))
    D=g['D']*k_*(1-.18*side-(.24 if back else 0)); v=g['v']; T=D/v; du=g['du']; c=D*du; a=c*g['fr']; d=Vector((math.sin(r(th)),math.cos(r(th)),0)); lo=(D/(g['D']*k_))
    fwd=1-side*.45
    if back: sp=[(0,-26),(.4,0),(.75,0),(1,8)]; fp=[(0,8),(.35,-16),(.7,-30),(1,-26)]; hs=.75; sw=[(.35,-.24*lo,.12+.11),(.7,.22*lo,.12+.10)]; a=c*.5
    else: sp=[(t,q*(fwd if t==1 else 1)) for t,q in g['sp']]; fp=[(t,q*fwd) for t,q in g['fp']]; sw=[(t,y*lo,.125+(z-.125)*fwd) for t,y,z in g['sw']]
    fy=psi*1.08; lean=g['lean']*(1 if not back else (.95 if kind=='Crouch' else -.25)); ll=lean if kind=='Crouch' else lean*(1-.5*side); w=g['w']*(.88 if F else 1)
    def ankle(al,z,s,pit):
        base=d*al+Rz(psi)@Vector((s*w,0,0)); piv=(BALL if pit<0 else HEEL); o=(dAB if pit<0 else dAH); p0=Vector((0,piv.y-ANK.y,piv.z)); rel=p0+Rx(pit)@o; return base+Rz(fy)@Vector((0,rel.y,0))+Vector((0,0,rel.z+z))
    zc=lambda s_:0
    def foot(ph,s):
        ph%=1
        if ph<du:
            u=ph/du; pit=curve(sp,u,m1=None); pit=min(0,pit) if sp[0][1]<=0 and u<.9 and not back else pit; toe=-pit if pit<0 else 0; return ankle(a-c*u,0,s,pit),fy,pit,toe
        u=(ph-du)/(1-du); vs=-D*(1-du); e=ankle(a-c,0,s,sp[-1][1]); st=ankle(a,0,s,sp[0][1]); lat=lambda p:p-d*p.dot(d); y0,y1=e.dot(d),st.dot(d)
        al=curve([(0,y0)]+[(t,y) for t,y,z in sw]+[(1,y1)],u,vs*.8,vs*.7); z=curve([(0,e.z)]+[(t,z) for t,y,z in sw]+[(1,st.z)],u,.55 if not back else .3,-.35); pit=curve(fp,u)
        p=lat(e).lerp(lat(st),ss(u))+d*al; p.z=max(z,ANK.z+.004); toe=-sp[-1][1]*(1-ss(u/.18)) if sp[-1][1]<0 else 0
        # never let the sole pass through the floor
        m=min((Rx(pit)@Vector((0,y,-ANK.z))).z for y in(-.07,.13+.03)); p.z=max(p.z,-m+.006); return p,fy,pit,toe
    N=round(T*60); sw_=1.5 if F else 1.0; h0=[g['dz']]
    def pose(ph):
        mid=du/2; hz=PEL.z-h0[0]-g['bob']*C(2*(ph-mid)); x=g['sway']*sw_*C(ph-mid); pr=Rz(psi+g['pt']*sw_*fwd*C(ph)*(-1 if back else 1))@Ry(-(3.2 if kind!='Walk' else 2.6)*sw_*C(ph-mid))@Rx(-(ll*.35)-(1.2*C(2*(ph-mid))))
        cr=Rz(-g['ct']*C(ph-.02)*(1-.4*side)*(-1 if back else 1)+psi*.12)@Ry(1.6*C(ph-mid))@Rx(-ll-1.5*C(2*(ph-mid)-.1)); hr=Rz(-1.2*C(ph))@Ry(.8*C(ph-mid))@Rx((-10 if kind=='Crouch' else -3)-1.0*C(2*(ph-mid)-.12))
        arms={}
        for s,q,o in((1,'r',.5),(-1,'l',0)):
            z=C(ph-o-.02)*(-1 if back else 1); am=g['aa']*(1-.35*side)*(.7 if back else 1)*(.92 if F else 1); fw=max(0,z)
            arms[q]=dict(sw=g['am']+ll*.6+am*z,add=AD-(3 if kind in('Jog','Sprint') else 0),inn=(6+16*fw) if kind!='Walk' else 4+5*fw,el=g['em']+(8 if F and kind in('Jog','Sprint') else 0)+g['ea']*C(ph-o-.06),clz=4*z,cly=2,curl=g['cu'],pro=14 if kind!='Walk' else 4)
        back_=Rz(psi)@Vector((0,-.03 if kind!='Crouch' else -.13,0)); feet={'r':foot(ph,1),'l':foot(ph+.5,-1)}
        return dict(pp=Vector((PEL.x,PEL.y,hz))+Rz(psi)@Vector((x,0,0))+back_*(1 if kind!='Walk' else .3),pr=pr,cr=cr,hr=hr,feet=feet,arms=arms,kn=3 if kind!='Crouch' else 12)
    for _ in range(40):   # hips just low enough for both feet to reach the ground through the whole contact
        P=[pose(i/N) for i in range(N)]; [solve(p) for p in P]; o=0
        for i,p in enumerate(P):
            if (i/N)%1<du or ((i/N)+.5)%1<du: o=max(o,p['over'])
        if o<.0005: break
        h0[0]+=o*.7+.0005
    nm=kind+('_F' if th==0 else '_%s%d'%('R' if th>0 else 'L',abs(th)) if abs(th)<180 else '_B'); INFO[nm]=dict(kind=kind,theta=th,stride=D*100,speed=v*100,duty=du,drop=h0[0]); write(nm,[pose(i/N) for i in range(N+1)],True)
for kd in('Walk','Jog','Crouch'):
    for th in(0,45,90,135,180,-45,-90,-135): gait(kd,th)
for th in(0,45,-45): gait('Sprint',th)
def flat(x,y,yaw,z=0,pit=0,toe=0):
    p=Vector((x,y+ANK.y,ANK.z+z))
    if pit<0: q=Vector((0,BALL.y-ANK.y,BALL.z))+Rx(pit)@dAB; p=Vector((x,y+ANK.y,z))+Rz(yaw)@Vector((0,q.y,0))+Vector((0,0,q.z)); toe=-pit
    return p,yaw,pit,toe
I3=Matrix.Identity(3); fx=.095 if F else .125
def idle(t):   # 4 s, two breaths; weight drifts from leg to leg
    b=math.sin(2*math.pi*2*t); s1=math.sin(2*math.pi*t); hipx=(.022 if F else .010)+.010*s1
    A={q:dict(sw=(1 if F else 3)+1.2*b+(1.5 if q=='l' else 0),add=AD-4-1.0*b,inn=3,el=(20 if F else 14)+1.5*b,cly=1.5+1.4*b,curl=22 if q=='l' else 27,pro=6) for q in 'rl'}
    return dict(pp=Vector((hipx,PEL.y,PEL.z-.014-.002*b)),pr=Rz(3*(1 if F else .4))@Ry((3.0 if F else 1.0)+.8*s1)@Rx(-1),cr=Rz(1*s1)@Ry(-(1.8 if F else .5)-.6*s1)@Rx(1.4*b-1),hr=Rz(2.5*math.sin(2*math.pi*t+1))@Rx(-2-.8*b),feet=dict(r=flat(fx,-.02,-8),l=flat(-fx-.01,.05 if F else .03,12)),arms=A)
def cidle(t):
    b=math.sin(2*math.pi*2*t); s1=math.sin(2*math.pi*t); A={q:dict(sw=(34 if q=='l' else 20)+1.5*b,add=AD-6,inn=12,el=(66 if q=='l' else 58)+1.5*b,cly=1.5*b,curl=26,pro=12) for q in 'rl'}
    return dict(pp=Vector((.008*s1,PEL.y-.10,PEL.z-.31-.003*b)),pr=Rz(-8)@Rx(-16),cr=Rz(-3)@Rx(-44+1.2*b),hr=Rz(1.5*s1)@Rx(-10-.6*b),feet=dict(r=flat(.13,-.17,-10,0,-32),l=flat(-.13,.16,8)),arms=A,kn=14)
def turn(t):   # small steps on the spot while the body comes round
    lift=lambda p:(max(0,math.sin(2*math.pi*p)))**1.0
    a,b=lift(t),lift(t+.5); P=idle(0); P['feet']=dict(r=flat(fx,-.02+.05*0,-8,.075*a,-22*a),l=flat(-fx-.01,.03,12,.075*b,-22*b)); P['pp']=Vector((-.03*a+.03*b,PEL.y,PEL.z-.022-.008*abs(math.sin(2*math.pi*t)))); return P
def air(tuck,arm,lean,ang=0,leg=0):
    A={q:dict(sw=arm*(.75 if q=='r' else 1.1)+ang*(1 if q=='r' else -1),add=AD-34-abs(arm)*.12,inn=4,el=74,cly=5,curl=30,pro=8) for q in 'rl'}
    ft=lambda s,q,m,yy:(Vector((s*fx,ANK.y+yy+leg*s,ANK.z+tuck*m)),-s*6,-30+18*(m<1),0)
    return dict(pp=Vector((0,PEL.y,PEL.z-.01)),pr=Rx(-lean*.4),cr=Rx(-lean),hr=Rx(-4),feet=dict(r=ft(1,'r',1.15,-.14),l=ft(-1,'l',.7,.12)),arms=A,kn=6)
def mixP(a,b,t):
    m=lambda x,y:x+(y-x)*t; return dict(pp=a['pp'].lerp(b['pp'],t),pr=sl(a['pr'],b['pr'],t),cr=sl(a['cr'],b['cr'],t),hr=sl(a['hr'],b['hr'],t),kn=m(a.get('kn',3),b.get('kn',3)),feet={q:(a['feet'][q][0].lerp(b['feet'][q][0],t),)+tuple(m(a['feet'][q][i],b['feet'][q][i]) for i in(1,2,3)) for q in 'rl'},arms={q:{k:m(a['arms'][q].get(k,6 if k=='wr' else 0),b['arms'][q].get(k,6 if k=='wr' else 0)) for k in set(a['arms'][q])|set(b['arms'][q])} for q in 'rl'})
def squat(d,arm,lean): P=idle(0); P['pp']=Vector((0,PEL.y-d*.28,PEL.z-d)); P['pr']=Rx(-lean*.4); P['cr']=Rx(-lean); P['hr']=Rx(-6); P['kn']=9; P['arms']={q:dict(sw=arm,add=AD-14,inn=4,el=38,cly=2,curl=30,pro=8) for q in 'rl'}; return P
def seq(keys,t):
    for (t0,a),(t1,b) in zip(keys,keys[1:]):
        if t<=t1: return mixP(a,b,ss((t-t0)/(t1-t0)))
    return mixP(keys[-1][1],keys[-1][1],0)
push=squat(.0,30,4); push['feet']=dict(r=flat(fx,-.02,-8,.06,-58),l=flat(-fx-.01,.03,12,.06,-58)); push['pp']=Vector((0,PEL.y+.03,PEL.z+.115))
for nm,fn,N,lp in(('Idle',idle,240,1),('CrouchIdle',cidle,240,1),('Turn',turn,36,1),('JumpUp',lambda t:seq([(0,squat(.075,-30,14)),(.28,push),(1,air(.17,18,8))],t),22,0),('Fall',lambda t:air(.12+.012*math.sin(2*math.pi*t),12,2,9*math.sin(2*math.pi*t),.02*math.sin(2*math.pi*t)),60,1),('Land',lambda t:seq([(0,air(.03,12,2)),(.16,squat(.07,8,12)),(.38,squat(.17,-14,26)),(1,idle(0))],t),30,0)):
    INFO[nm]=dict(kind=nm); write(nm,[fn(i/N) for i in range(N+1)],bool(lp))
json.dump(INFO,open(B+'work/%s_anims.json'%n,'w'),indent=1)
bpy.ops.wm.save_as_mainfile(filepath=B+'%s_hazmat_rigged.blend'%n)
# ---- contact sheets
exec(open('C:/Users/Sam/Documents/ConcreteMaze/scripts/h3_pose.py').read().split('def rot(')[0].split("W='")[0].replace('import bpy,sys,math',''))
W=B+'work/sheet/'; os.makedirs(W,exist_ok=True); exec("sc=bpy.context.scene\n"+open('C:/Users/Sam/Documents/ConcreteMaze/scripts/h3_pose.py').read().split('def rot(')[0].split("type=='ARMATURE')")[1])
bpy.ops.mesh.primitive_plane_add(size=30); c.data.ortho_scale=2.1; sc.render.resolution_x=360; sc.render.resolution_y=440; sc.eevee.taa_render_samples=8
def sheet(nm,d,k=8):
    a=bpy.data.actions[nm]; ar.animation_data.action=a; N=INFO[nm]['frames']-1
    for i in range(k):
        sc.frame_set(round(i*N/(k if INFO[nm]['loop'] else k-1))); c.location=Vector(d)*6+Vector((0,0,.92)); c.rotation_euler=(-Vector(d)).to_track_quat('-Z','Y').to_euler(); sc.render.filepath=W+'%s_%s_%d_%d.jpg'%(n,nm,round(d[0]*10),i); bpy.ops.render.render(write_still=True)
for q in sys.argv[sys.argv.index('--')+2:]:
    nm,v=q.split(':'); sheet(nm,dict(s=(1,0,.06),f=(.3,.95,.1),b=(-.5,-.85,.15))[v])
print('## SHEETS DONE',flush=True)
