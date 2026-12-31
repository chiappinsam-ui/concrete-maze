
import bpy,json,math,os,numpy as np
B='C:/Users/Sam/Documents/ConcreteMaze'; O=B+'/export/ue'; os.makedirs(O,exist_ok=True); sc=bpy.context.scene
def T(o):
    m=o.matrix_world; l=m.translation; return [round(l.x,4),round(l.y,4),round(l.z,4),round(math.degrees(m.to_euler().z),3)]
sc.frame_set(1); A={o.name:T(o) for o in bpy.data.objects}
sc.frame_set(300); E={o.name:T(o) for o in bpy.data.objects}
sc.frame_set(121); M={o.name:T(o) for o in bpy.data.objects}
sc.frame_set(1)
st={}; mv=[]
for o in bpy.data.objects:
    if o.type!='MESH' or o.name=='Haze': continue
    n=o.name; me=o.data.name
    if '_Leaf' in n or n.startswith('ShiftWall') or n.startswith('Platform_'):
        ch=[c.data.name for c in o.children]; k='door' if '_Leaf' in n else 'shift' if n.startswith('Shift') else 'platform'
        mv.append(dict(name=n,kind=k,mesh=me,steel=ch[0] if ch else '',a=A[n],b=(M if k=='platform' else E)[n]))
    elif re_ok(n) if False else (n.startswith('Steel') or '_Steel' in n or n.startswith('PlatformSteel')): continue
    else: st.setdefault(me,[]).append(A[n]+[n.split('.')[0]])
json.dump(dict(statics=st,movers=mv,maze=json.load(open(B+'/export/layout.json'))),open(O+'/scene.json','w'))
used=set(st)|{m['mesh'] for m in mv}|{m['steel'] for m in mv if m['steel']}
info={}
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
for n in sorted(used):
    me=bpy.data.meshes[n]; o=bpy.data.objects.new(n,me); sc.collection.objects.link(o)
    if 'Col' in me.color_attributes:
        c=me.color_attributes['Col']; a=np.empty(len(c.data)*4,np.float32); c.data.foreach_get('color',a); a=np.sqrt(np.clip(a,0,1)); c.data.foreach_set('color',a); me.color_attributes.active_color=c
    for q in bpy.context.selected_objects: q.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o
    bpy.ops.export_scene.gltf(filepath=O+'/'+n+'.glb',export_format='GLB',use_selection=True,export_materials='PLACEHOLDER',export_vertex_color='ACTIVE',export_active_vertex_color_when_no_material=True,export_animations=False,export_tangents=False)
    co=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',co); co=co.reshape(-1,3)
    info[n]=dict(min=co.min(0).tolist(),max=co.max(0).tolist(),mats=[m.name for m in me.materials],polys=len(me.polygons)); bpy.data.objects.remove(o)
json.dump(info,open(O+'/meshes.json','w'),indent=1)
print('## exported',len(info),'movers',len(mv),{k:len(v) for k,v in st.items()},flush=True)
