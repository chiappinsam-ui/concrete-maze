# Gives each hand real finger joints: three per finger and a second one in the thumb. Old finger bones stay (the clips use them) but no longer move skin.
# Run on characters/<name>_hazmat_rigged.blend:  -- <out.blend> <out.json>
import bpy,sys,json,numpy as np
OUT,JS=sys.argv[sys.argv.index('--')+1:][:2]
ar=next(o for o in bpy.data.objects if o.type=='ARMATURE'); ob=next(o for o in bpy.data.objects if o.type=='MESH'); me=ob.data; N=len(me.vertices)
V=np.empty(N*3); me.vertices.foreach_get('co',V); V=V.reshape(-1,3)*100
G={g.name:g for g in ob.vertex_groups}; B=ar.data.bones; nz=lambda v:v/np.linalg.norm(v)
E0=np.empty(len(me.edges)*2,np.int64); me.edges.foreach_get('vertices',E0); E0=E0.reshape(-1,2)
def wts(name):
    w=np.zeros(N); gi=G[name].index
    for v in me.vertices:
        for g in v.groups:
            if g.group==gi: w[v.index]=g.weight
    return w
def comps(k,e):
    lab=np.where(k,np.arange(len(k)),-1); e=e[k[e].all(1)]
    while True:
        a=np.minimum(lab[e[:,0]],lab[e[:,1]]); n=lab.copy(); np.minimum.at(n,e[:,0],a); np.minimum.at(n,e[:,1],a); m=n>=0; n[m]=n[n[m]]
        if (n==lab).all(): return lab
        lab=n
sm=lambda x:np.clip(x,0,1)**2*(3-2*np.clip(x,0,1))
NM=('index','middle','ring','pinky'); RAT=dict(index=.90,middle=1.,ring=.93,pinky=.76); NEW={}; INFO={}
for s in 'rl':
    P=lambda n:np.array(B[n+'_'+s].head_local)*100
    H=P('hand'); out=nz(P('fingers_01')-H); y=np.array([0,1.,0]); th=nz(y-out*out[1]); pa=nz(np.cross(out,th)); pa*=-np.sign(pa[0])*(1 if s=='r' else -1)
    wh,w1,w2,wt=[wts(n+'_'+s) for n in('hand','fingers_01','fingers_02','thumb_01')]; F=wh+w1+w2; ids=np.where(F+wt>.02)[0]; mp=-np.ones(N,int); mp[ids]=np.arange(len(ids)); X=V[ids]-H; o,t,p=X@out,X@th,X@pa
    e=mp[E0]; e=e[(e>=0).all(1)]; _,inv=np.unique(np.round(X,3),axis=0,return_inverse=True); inv=inv.ravel(); first=np.full(inv.max()+1,-1); first[inv[::-1]]=np.arange(len(inv))[::-1]; e=np.vstack([e,np.stack([np.arange(len(inv)),first[inv]],1)])
    fk=wt[ids]<.5
    for L in np.arange(1.5,12,.1):
        lab=comps(fk&(o>L),e); c=[q for q in np.unique(lab[lab>=0]) if (lab==q).sum()>=25 and np.ptp(o[lab==q])>.8]
        if len(c)==4: break
    assert len(c)==4,(s,L,len(c)); c=sorted(c,key=lambda q:-t[lab==q].mean()); K=[lab==q for q in c]; tips=[np.where(k)[0][o[k].argmax()] for k in K]; own=[L]*4
    for L2 in np.arange(L-.1,1.5,-.1):   # each finger goes down to its own web
        l2=comps(fk&(o>L2),e); r=[l2[q] for q in tips]
        for j in range(4):
            if own[j]>L2+.15: continue
            if r.count(r[j])==1: K[j]=l2==r[j]; own[j]=L2
    print('##',s,'webs',[round(x,1) for x in own])
    mid=X[K[1]]; free=(mid@out).max()-own[1]; full=free+min(free/3,1.8); J=[]; fin=-np.ones(len(ids),int); S=np.zeros((4,len(ids)))
    for j,q in enumerate(c):
        k=K[j]; fin[k]=j; Y=X[k]; d=nz(np.linalg.svd(Y-Y.mean(0),full_matrices=False)[2][0]); d*=np.sign(d@out); u=Y@d; lo,hi=u.min(),u.max(); cs=[]
        for a in np.linspace(lo+.3,hi-.3,7):
            m=abs(u-a)<.35
            if m.sum()>5: z=Y[m]; cs.append([a,*((np.percentile(z,3,axis=0)+np.percentile(z,97,axis=0))/2)])
        cs=np.array(cs); d0=nz(cs[2,1:]-cs[0,1:]); d0=nz(d0*.12+d*.88); ln=full*RAT[NM[j]]; tip=Y[u.argmax()]
        def at(a):
            if a<cs[0,0]: return cs[0,1:]+d0*(a-cs[0,0])
            return np.array([np.interp(a,cs[:,0],cs[:,i]) for i in(1,2,3)])
        m0=hi-ln; pts=[at(m0)-pa*.15,at(m0+.46*ln),at(m0+.75*ln)]; J.append((pts,tip,hi,ln,d,m0,k)); S[j]=X@d-m0
        INFO['%s_%s'%(NM[j],s)]=dict(len=float(ln))
    for j in(1,2):   # knuckles sit in one arc: pull a stray one back into line with its neighbours
        q=[J[i][0][0]@pa for i in(j-1,j+1)]; w=np.mean(q)-J[j][0][0]@pa
        if abs(w)>.4: J[j][0][0]=J[j][0][0]+pa*(w-np.sign(w)*.15)
    # how much every vertex belongs to each finger: outright past the web, shared across the knuckles before it
    lat=np.zeros((4,len(ids)))
    for j,(pts,tip,hi,ln,d,m0,k) in enumerate(J):
        a=X-pts[0]; r=a-np.outer(a@d,d); side=nz(th-d*(th@d)); lat[j]=np.exp(-((r@side)/.95)**2)+1e-9
    lat/=lat.sum(0); 
    for j in range(4): m=fin==j; lat[:,m]=0; lat[j,m]=1
    # smooth the step from shared to outright
    for _ in range(3):
        acc=lat.copy(); cnt=np.ones(len(ids)); 
        for q in(0,1): np.add.at(cnt,e[:,q],1); [np.add.at(acc[j],e[:,q],lat[j][e[:,1-q]]) for j in range(4)]
        new=acc/cnt; keep=np.zeros(len(ids),bool)
        for j,(pts,tip,hi,ln,d,m0,k) in enumerate(J): keep|=(fin==j)&(S[j]>.32*ln)
        lat=np.where(keep,lat,new)
    lat/=lat.sum(0); W=np.zeros((4,3,len(ids)))
    for j,(pts,tip,hi,ln,d,m0,k) in enumerate(J):
        palm=np.clip((X-pts[0])@pa/1.0,-1,1); u=S[j]; a=sm((u-palm*.55+.85)/1.7); b=sm((u-.46*ln+.42)/.84); g=sm((u-.75*ln+.34)/.68); W[j,0]=lat[j]*a*(1-b); W[j,1]=lat[j]*a*b*(1-g); W[j,2]=lat[j]*a*b*g
    T0=P('thumb_01')-H; Td=np.array((.53,3.42,-2.24) if 'Female' in ar.name else (-1.04,4.01,-3.64)); Td[0]*=1 if s=='r' else -1; Td=nz(Td); tk=wt[ids]>.6; tu=(X-T0)@Td; tl=tu[tk].max(); ip=.56*tl; m=tk&(abs(tu-ip)<.5); IP=(np.percentile(X[m],3,axis=0)+np.percentile(X[m],97,axis=0))/2; t2=sm((tu-ip+.45)/.9)
    ft=F[ids]; ww={}
    for j in range(4):
        for i in range(3): ww['f_%s_0%d_%s'%(NM[j],i+1,s)]=ft*W[j,i]
    ww['hand_'+s]=ft*(1-W.sum((0,1))); ww['thumb_01_'+s]=wt[ids]*(1-t2); ww['thumb_02_'+s]=wt[ids]*t2; ww['fingers_01_'+s]=ww['fingers_02_'+s]=np.zeros(len(ids))
    for n,w in ww.items():
        g=G.get(n) or ob.vertex_groups.new(name=n); 
        for i,x in zip(ids,w):
            if x>.004: g.add([int(i)],float(x),'REPLACE')
            else: g.remove([int(i)])
    for j,(pts,tip,hi,ln,d,m0,k) in enumerate(J):
        for i in range(3): NEW['f_%s_0%d_%s'%(NM[j],i+1,s)]=(pts[i]+H,(pts[i+1] if i<2 else pts[2]+nz(pts[2]-pts[1])*.25*ln)+H,'hand_'+s if i==0 else 'f_%s_0%d_%s'%(NM[j],i,s))
    NEW['thumb_02_'+s]=(IP+H,IP+H+Td*(tl-ip),'thumb_01_'+s)
bpy.context.view_layer.objects.active=ar; bpy.ops.object.select_all(action='DESELECT'); ar.hide_set(False); ar.select_set(True); bpy.ops.object.mode_set(mode='EDIT')
for n,(a,b,par) in NEW.items():
    q=ar.data.edit_bones.new(n); q.head=a/100; q.tail=b/100; q.parent=ar.data.edit_bones[par]; q.use_connect=False; q.use_deform=True
bpy.ops.object.mode_set(mode='OBJECT')
for v in me.vertices:   # four bones at most on a vertex
    g=sorted(((q.weight,q.group) for q in v.groups),reverse=True)
    if len(g)>4 and g[4][0]>0:
        t=sum(q[0] for q in g[:4])
        for w,i in g[4:]: ob.vertex_groups[i].remove([v.index])
        for w,i in g[:4]: ob.vertex_groups[i].add([v.index],w/t*sum(q[0] for q in g),'REPLACE')
mx=max(len([g for g in v.groups if g.weight>.004]) for v in me.vertices); print('## most bones on a vertex',mx,'bones',len(ar.data.bones))
json.dump(INFO,open(JS,'w')); bpy.ops.wm.save_as_mainfile(filepath=OUT); print('## FINGERS DONE',flush=True)
