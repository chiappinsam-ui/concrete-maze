import bpy,json,sys
from mathutils import Vector
B='C:/Users/Sam/Documents/ConcreteMaze/'; o={}
for n in('male','female'):
    bpy.ops.wm.open_mainfile(filepath=B+'characters/%s_hazmat_rigged.blend'%n); ar=next(q for q in bpy.data.objects if q.type=='ARMATURE'); d={}
    for b in ar.data.bones:
        if b.name.endswith('_r') and any(k in b.name for k in('hand','thumb','finger')): d[b.name]=[[round(v*100,2) for v in p] for p in(b.head_local,b.tail_local)]
    me=next(q for q in bpy.data.objects if q.type=='MESH' and q.vertex_groups.get('thumb_01_r'))
    for g in('thumb_01_r','fingers_01_r','fingers_02_r'):
        i=me.vertex_groups[g].index; v=[me.matrix_world@x.co*100 for x in me.data.vertices if any(q.group==i and q.weight>.35 for q in x.groups)]; h=Vector(d[g][0]); print(n,g,len(v));
        if not v: continue
        t=max(v,key=lambda p:(p-h).length); c=sum(v,Vector())/len(v); d[g+'_mesh']=dict(n=len(v),far=[round(x,2) for x in t],cen=[round(x,2) for x in c],mn=[round(min(p[k] for p in v),2) for k in range(3)],mx=[round(max(p[k] for p in v),2) for k in range(3)])
    o[n]=d
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=B+'flashlight/SM_Flashlight.fbx'); q=[x for x in bpy.data.objects if x.type=='MESH']
v=[x.matrix_world@p.co for x in q for p in x.data.vertices]; L=[max(p[k] for p in v)-min(p[k] for p in v) for k in range(3)]; ax=L.index(max(L)); lo=min(p[ax] for p in v); pr=[]
for k in range(16):
    a=lo+L[ax]*k/16; s=[p for p in v if a<=p[ax]<a+L[ax]/16]; pr.append(round(max(((p[(ax+1)%3])**2+(p[(ax+2)%3])**2)**.5 for p in s),3) if s else None)
o['torch']=dict(size=L,axis=ax,lo=lo,prof=pr); json.dump(o,open(B+'janitor/hand.json','w')); print('HAND DONE')
