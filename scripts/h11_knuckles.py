# Male only: moves his finger joints down to the real knuckles (they sat about 3 cm up the fingers, so he could not make a fist) and re-shares the skin round them.
#   blender -b characters/male_hazmat_rigged.blend --python h11_knuckles.py -- OUT.blend
import bpy,sys,numpy as np
OUT=sys.argv[sys.argv.index('--')+1]
ar=next(o for o in bpy.data.objects if o.type=='ARMATURE'); ob=next(o for o in bpy.data.objects if o.type=='MESH'); me=ob.data; N=len(me.vertices); B=ar.data.bones
if ar.get('knuckles_v2'): raise SystemExit('knuckles already done')
V=np.empty(N*3); me.vertices.foreach_get('co',V); V=V.reshape(-1,3)*100; G={g.name:g for g in ob.vertex_groups}; nz=lambda v:v/np.linalg.norm(v); sm=lambda x:np.clip(x,0,1)**2*(3-2*np.clip(x,0,1))
E0=np.empty(len(me.edges)*2,np.int64); me.edges.foreach_get('vertices',E0); E0=E0.reshape(-1,2)
# knuckle, middle joint, end joint and tip, measured on the mesh where the fingers are thickest: along the hand, towards the thumb, towards the palm (cm from the hand joint)
FG=dict(index=((3.7,1.15,-1.55),(8.0,1.7,-1.75),(10.55,1.9,-1.2),(12.9,1.9,-.2)),middle=((3.95,-.7,-1.8),(8.25,-.6,-2.1),(11.35,-.6,-1.4),(13.9,-.8,-.2)),ring=((3.6,-2.65,-2.15),(7.9,-2.8,-2.3),(10.6,-3.2,-1.25),(12.7,-3.55,-.1)),pinky=((3.15,-4.3,-2.4),(6.95,-4.9,-2.4),(8.95,-5.4,-1.1),(10.2,-5.8,-.3)))
NM=list(FG); WEB=5.3; NEW={}
W0=[{g.group:g.weight for g in v.groups} for v in me.vertices]
for s in 'rl':
    P=lambda n:np.array(B[n+'_'+s].head_local)*100
    H=P('hand'); out=nz(P('fingers_01')-H); y=np.array([0,1.,0]); th=nz(y-out*out[1]); pa=nz(np.cross(out,th)); pa*=-np.sign(pa[0])*(1 if s=='r' else -1)
    fb=[G['f_%s_0%d_%s'%(n,i,s)] for n in NM for i in(1,2,3)]; own=[G['hand_'+s].index]+[g.index for g in fb]
    F=np.array([sum(w.get(i,0) for i in own) for w in W0]); ids=np.where(F>.02)[0]; X=V[ids]-H; L=np.stack([X@out,X@th,X@pa],1); mp=-np.ones(N,int); mp[ids]=np.arange(len(ids))
    e=mp[E0]; e=e[(e>=0).all(1)]; _,inv=np.unique(np.round(X,3),axis=0,return_inverse=True); inv=inv.ravel(); first=np.full(inv.max()+1,-1); first[inv[::-1]]=np.arange(len(inv))[::-1]; e=np.vstack([e,np.stack([np.arange(len(inv)),first[inv]],1)])
    n=len(ids); lat=np.zeros((4,n)); S=np.zeros((4,n)); D=np.zeros((4,n)); LN=[]; palm=np.zeros((4,n))
    for j,k in enumerate(NM):
        p=np.array(FG[k]); d=np.diff(p,axis=0); ln=np.linalg.norm(d,axis=1); cu=np.r_[0,np.cumsum(ln)]; u=d/ln[:,None]; best=np.full(n,1e9)
        for i in range(3):   # how far along the finger each bit of skin is, and how far off it
            t=(L-p[i])@u[i]; tc=np.clip(t,-1e9 if i==0 else 0,1e9 if i==2 else ln[i]); q=np.linalg.norm(L-p[i]-tc[:,None]*u[i],axis=1); m=q<best; best[m]=q[m]; S[j,m]=(cu[i]+tc)[m]
        D[j]=best; LN.append(cu); palm[j]=np.clip((L-p[0])@np.array([0,0,1.])/1.2,-1,1); c=np.interp(L[:,0],p[:,0],p[:,1]); lat[j]=np.exp(-((L[:,1]-c)/.95)**2)+1e-9
    fin=np.where(L[:,0]>WEB,D.argmin(0),-1); lat/=lat.sum(0)
    for j in range(4): m=fin==j; lat[:,m]=0; lat[j,m]=1
    keep=(L[:,0]>WEB+.7)
    for _ in range(4):
        acc=lat.copy(); cnt=np.ones(n)
        for q in(0,1):
            np.add.at(cnt,e[:,q],1)
            for j in range(4): np.add.at(acc[j],e[:,q],lat[j][e[:,1-q]])
        lat=np.where(keep,lat,acc/cnt)
    lat/=lat.sum(0); W=np.zeros((4,3,n))
    for j in range(4):
        u=S[j]; c=LN[j]; a=sm((u-palm[j]*.5+.95)/1.9); b=sm((u-c[1]+.6)/1.2); g=sm((u-c[2]+.45)/.9); W[j,0]=lat[j]*a*(1-b); W[j,1]=lat[j]*a*b*(1-g); W[j,2]=lat[j]*a*b*g
    ft=F[ids]; ww={'hand_'+s:ft*(1-W.sum((0,1)))}
    for j,k in enumerate(NM):
        for i in range(3):
            ww['f_%s_0%d_%s'%(k,i+1,s)]=ft*W[j,i]; p=np.array(FG[k]); w3=lambda q:H+out*q[0]+th*q[1]+pa*q[2]; NEW['f_%s_0%d_%s'%(k,i+1,s)]=(w3(p[i]),w3(p[i+1]))
    for nme,w in ww.items():
        for i,x in zip(ids,w):
            if x>.004: G[nme].add([int(i)],float(x),'REPLACE')
            else: G[nme].remove([int(i)])
    print('##',s,'skin shared',n,'fingers',[int((fin==j).sum()) for j in range(4)])
for v in me.vertices:   # four bones at most on a vertex, always adding up to one
    g=sorted(((q.weight,q.group) for q in v.groups),reverse=True); t=sum(q[0] for q in g[:4])
    for w,i in g[4:]: ob.vertex_groups[i].remove([v.index])
    if t>0 and (len(g)>4 or abs(t-1)>.002):
        for w,i in g[:4]: ob.vertex_groups[i].add([v.index],w/t,'REPLACE')
vl=bpy.context.view_layer; ar.hide_set(False); bpy.ops.object.select_all(action='DESELECT'); vl.objects.active=ar; ar.select_set(True); bpy.ops.object.mode_set(mode='EDIT'); eb=ar.data.edit_bones
for k in NEW: eb[k].use_connect=False
for k,(a,b) in NEW.items(): r=eb[k].roll; eb[k].head=a/100; eb[k].tail=b/100; eb[k].roll=r
bpy.ops.object.mode_set(mode='OBJECT'); ar['knuckles_v2']=1
print('## weights off',sum(abs(sum(g.weight for g in v.groups)-1)>.02 for v in me.vertices),'most bones',max(len(v.groups) for v in me.vertices))
bpy.ops.wm.save_as_mainfile(filepath=OUT,compress=True); print('## SAVED',OUT,flush=True)
