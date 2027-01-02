# Male only: brings the shoulders in, and carries the forearm muscle further down into a slim wrist.
#   blender -b FILE --python h9_arms.py -- rig OUT.blend MAP.npz        (writes the map the next one needs)
#   blender -b FILE --python h9_arms.py -- src OUT.blend MAP.npz
import bpy,sys,numpy as np
from mathutils.kdtree import KDTree
MODE,OUT,MAP=sys.argv[sys.argv.index('--')+1:][:3]
D=.045                                                                                   # metres each shoulder moves in
# forearm thickness, multiplied: 0 = elbow, 1 = hand joint
KT=[-.15,0,.10,.20,.30,.40,.50,.60,.70,.80,.88,.96,1.06,1.18]; KS=[1,1.0,1.04,1.13,1.32,1.53,1.67,1.32,1.10,.91,.84,.86,.95,1.0]
def pch(x,y,z):
    x,y=np.array(x,float),np.array(y,float); h=np.diff(x); d=np.diff(y)/h; m=np.zeros(len(x))
    for i in range(1,len(x)-1): m[i]=0 if d[i-1]*d[i]<=0 else 2*d[i-1]*d[i]/(d[i-1]+d[i])
    i=np.clip(np.searchsorted(x,z)-1,0,len(h)-1); t=np.clip((z-x[i])/h[i],0,1); return y[i]*(2*t**3-3*t*t+1)+m[i]*h[i]*(t**3-2*t*t+t)+y[i+1]*(-2*t**3+3*t*t)+m[i+1]*h[i]*(t**3-t*t)
ss=lambda a,b,x:(lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
def get(me): a=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',a); return a.reshape(-1,3).astype(np.float64)
def put(me,a): me.vertices.foreach_set('co',a.astype(np.float32).ravel()); me.update()
def axis(Q,A0,d,L):                                                                      # the middle of the arm, all the way along
    t=(Q-A0)@d/L; r=np.linalg.norm(Q-A0-((Q-A0)@d)[:,None]*d,axis=1); T=np.arange(-.15,1.26,.05); C=[]
    for k in T:
        q=Q[(abs(t-k)<.03)&(r<.11)]; C.append((np.percentile(q,2,axis=0)+np.percentile(q,98,axis=0))/2-A0-d*L*k)
    C=np.array(C)
    for _ in range(3): C[1:-1]=(C[:-2]+C[1:-1]*2+C[2:])/4
    return T,C
def fore(P,mask,A0,A1,ax):
    d=A1-A0; L=np.linalg.norm(d); d=d/L; t=(P-A0)@d/L; r=np.linalg.norm(P-A0-((P-A0)@d)[:,None]*d,axis=1); m=mask&(t>KT[0])&(t<KT[-1])&(r<.12); T,C=ax; c=np.stack([np.interp(t[m],T,C[:,i]) for i in range(3)],1); c-=np.outer(c@d,d); b=A0+np.outer(t[m]*L,d)+c; Q=P.copy(); Q[m]=b+(P[m]-b)*pch(KT,KS,t[m])[:,None]; return Q
if MODE=='rig':
    ar=next(o for o in bpy.data.objects if o.type=='ARMATURE'); ob=next(o for o in bpy.data.objects if o.type=='MESH'); me=ob.data; P=get(me); N=len(P)
    if ar.get('arms_v2'): raise SystemExit('arms already done')
    gn=[g.name for g in ob.vertex_groups]; isarm=[n.startswith(('upperarm_','lowerarm_','hand_','fingers_','thumb_','f_')) for n in gn]; side=[1 if n.endswith('_r') else -1 for n in gn]
    wa=np.zeros(N); wl=np.zeros(N); sd=np.sign(P[:,0]); lo=[n.startswith(('lowerarm_','hand_','fingers_','thumb_','f_')) for n in gn]; up=[n.startswith('upperarm_') for n in gn]
    for v in me.vertices:
        for g in v.groups:
            if isarm[g.group]: wa[v.index]+=g.weight
            if lo[g.group]: wl[v.index]+=g.weight
    si=[i for i,m in enumerate(me.materials) if m.name=='HZ_Skin'][0]; sk=np.zeros(N,bool)
    for p in me.polygons:
        if p.material_index==si: sk[list(p.vertices)]=True
    Q=P.copy(); A={}
    for s,g in(('r',1),('l',-1)):
        a,b=[np.array(ar.data.bones[k+'_'+s].head_local) for k in('lowerarm','hand')]; mk=sk&(sd==g)&(P[:,2]<a[2]+.06); d=b-a; L=np.linalg.norm(d); ax=axis(P[mk],a,d/L,L); Q=fore(Q,mk,a,b,ax); A[s]=(a,b,*ax)
    w=np.maximum(np.clip(wa,0,1),ss(.05,.275,abs(P[:,0]))*ss(1.06,1.24,P[:,2]))           # cloth, straps and arm all slide together
    Q[:,0]-=sd*D*w; put(me,Q)
    np.savez(MAP,P=P,dx=D*w*sd,sk=sk,**{k+str(i):x for k,v in A.items() for i,x in enumerate(v)})
    vl=bpy.context.view_layer; ar.hide_set(False); bpy.ops.object.select_all(action='DESELECT'); vl.objects.active=ar; ar.select_set(True); bpy.ops.object.mode_set(mode='EDIT'); eb=ar.data.edit_bones
    for s,g in(('r',1),('l',-1)):
        c=eb['clavicle_'+s]; L=c.length; k=[eb['upperarm_'+s]]+list(eb['upperarm_'+s].children_recursive)
        for b in k: b.use_connect=False
        new=[(b,b.head.copy(),b.tail.copy(),b.roll) for b in k]
        for b,h,t,r in new: h.x-=g*D; t.x-=g*D; b.head=h; b.tail=t; b.roll=r
        dr=(c.tail-c.head).normalized(); r=c.roll; c.tail=c.head+dr*(L-D); c.roll=r
    bpy.ops.object.mode_set(mode='OBJECT'); ar['arms_v2']=1; print('## joints',[round(ar.data.bones['upperarm_'+s].head_local.x,3) for s in 'rl'])
else:
    Z=np.load(MAP); S=1.86/2.989; OFF=.101; KEEP=set(bpy.data.collections["Sam's version"].objects) if bpy.data.collections.get("Sam's version") else set()
    obs=[o for o in bpy.data.objects if o.type=='MESH' and o not in KEEP and o.name.startswith(('HZ_','GM_','GasMask','Arms','OX_'))]; sk=Z['sk']; T={}
    for k,m in(('skin',sk),('rest',~sk)):
        i=np.where(m)[0]; kd=KDTree(len(i)); [kd.insert(Z['P'][j],int(j)) for j in i]; kd.balance(); T[k]=kd
    if any(o.get('arms_v2') for o in obs): raise SystemExit('arms already done')
    dx=Z['dx']
    for me in {o.data for o in obs}:
        o=next(q for q in obs if q.data==me); M=np.array(o.matrix_world); I=np.linalg.inv(M); P=get(me)@M[:3,:3].T+M[:3,3]; W=(P+(0,0,OFF))*S; arm=any(m and m.name=='HZ_Skin' for m in me.materials); Q=W.copy()
        if arm:
            for s,g in(('r',1),('l',-1)): mk=(np.sign(W[:,0])==g)&(W[:,2]<Z[s+'0'][2]+.06); Q=fore(Q,mk,Z[s+'0'],Z[s+'1'],(Z[s+'2'],Z[s+'3']))
        idx=np.where((W[:,2]>.55)&(abs(W[:,0])>.04))[0]; kd=T['skin' if arm else 'rest']; n=0
        for j in idx:
            r=kd.find_n(W[j],5)
            if r[0][2]>.08: continue
            w=[1/(q[2]+.002)**2 for q in r]; Q[j,0]-=sum(a*dx[q[1]] for a,q in zip(w,r))/sum(w); n+=1
        put(me,((Q/S-(0,0,OFF))-M[:3,3])@I[:3,:3].T); o['arms_v2']=1
        if n: print('## moved',o.name,n,'of',len(P))
bpy.ops.wm.save_as_mainfile(filepath=OUT,compress=True); print('## SAVED',OUT,flush=True)
