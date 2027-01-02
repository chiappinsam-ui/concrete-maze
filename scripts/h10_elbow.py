# Male only: puts the elbow joint in the real elbow (it sat about 6 cm down in the forearm) and re-shares the skin round it.
#   blender -b characters/male_hazmat_rigged.blend --python h10_elbow.py -- OUT.blend
import bpy,sys,numpy as np
OUT=sys.argv[sys.argv.index('--')+1]; UP=.064; HALF=.034; TILT=.42
ar=next(o for o in bpy.data.objects if o.type=='ARMATURE'); ob=next(o for o in bpy.data.objects if o.type=='MESH'); me=ob.data
if ar.get('elbow_v2'): raise SystemExit('elbow already done')
P=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',P); P=P.reshape(-1,3).astype(float); nz=lambda v:v/np.linalg.norm(v); J={}
si=[i for i,m in enumerate(me.materials) if m.name=='HZ_Skin'][0]; sk=np.zeros(len(P),bool)
for p in me.polygons:
    if p.material_index==si: sk[list(p.vertices)]=True
for s,g in(('r',1),('l',-1)):
    U,L,H=[np.array(ar.data.bones[n+'_'+s].head_local) for n in('upperarm','lowerarm','hand')]; d=nz(L-U); E0=L-d*UP
    R=P-E0; t=R@d; r=np.linalg.norm(R-np.outer(t,d),axis=1); q=P[sk&(abs(t)<.012)&(r<.09)&(np.sign(P[:,0])==g)]; c=(np.percentile(q,2,axis=0)+np.percentile(q,98,axis=0))/2; c=c-d*((c-E0)@d); E=c      # the middle of the arm at that height
    ax=nz(nz(E-U)+nz(H-E)); fw=np.array((0,1.,0)); fw=nz(fw-ax*(fw@ax)); J[s]=(E,ax,fw); gu,gl=ob.vertex_groups['upperarm_'+s],ob.vertex_groups['lowerarm_'+s]; n=0
    for v in me.vertices:
        a=b=0.
        for w in v.groups:
            if w.group==gu.index: a=w.weight
            elif w.group==gl.index: b=w.weight
        k=a+b
        if k<1e-4: continue
        x=P[v.index]-E; z=(x@ax)-TILT*(x@fw)*.5                                         # the point of the elbow goes with the forearm, the crease stays in front
        f=min(1,max(0,(z+HALF)/(2*HALF))); f=f*f*(3-2*f); n+=1
        if not sk[v.index] and z<-HALF: f=0.
        for h,w in((gu,k*(1-f)),(gl,k*f)):
            if w>.003: h.add([v.index],w,'REPLACE')
            else: h.remove([v.index])
    print('##',s,'joint was',L.round(3).tolist(),'now',E.round(3).tolist(),'upper',round(float(np.linalg.norm(E-U)),3),'fore',round(float(np.linalg.norm(H-E)),3),'verts',n)
bad=[v.index for v in me.vertices if abs(sum(w.weight for w in v.groups)-1)>.02]; print('## weights off',len(bad),'most bones',max(len(v.groups) for v in me.vertices))
vl=bpy.context.view_layer; ar.hide_set(False); bpy.ops.object.select_all(action='DESELECT'); vl.objects.active=ar; ar.select_set(True); bpy.ops.object.mode_set(mode='EDIT'); eb=ar.data.edit_bones
for s in 'rl':                                                                           # same bone directions as before, so every animation still turns the same way
    b=eb['lowerarm_'+s]; u=eb['upperarm_'+s]; 
    for c in b.children: c.use_connect=False
    b.use_connect=False; r=b.roll; dv=b.tail-b.head; E=J[s][0]; b.head=E; b.tail=b.head+dv.normalized()*(dv.length+UP); b.roll=r; r=u.roll; dv=u.tail-u.head; u.tail=u.head+dv.normalized()*(dv.length-UP); u.roll=r
bpy.ops.object.mode_set(mode='OBJECT'); ar['elbow_v2']=1
bpy.ops.wm.save_as_mainfile(filepath=OUT,compress=True); print('## SAVED',OUT,flush=True)
