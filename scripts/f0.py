
import bpy,json,math
from mathutils import Vector
W='C:/Users/Sam/Documents/ConcreteMaze/flashlight/'; o={}; dg=bpy.context.evaluated_depsgraph_get(); lo=Vector((1e9,)*3); hi=-lo
for x in bpy.data.objects:
    d=dict(t=x.type,loc=[round(v,3) for v in x.matrix_world.translation],rot=[round(math.degrees(v)) for v in x.matrix_world.to_euler()],par=x.parent.name if x.parent else None,hide=x.hide_render,mods=[m.type for m in x.modifiers])
    if x.type=='MESH':
        e=x.evaluated_get(dg); m=e.to_mesh(); c=[x.matrix_world@v.co for v in m.vertices]; d['tris']=sum(len(p.vertices)-2 for p in m.polygons); d['mats']=[s.name if s else None for s in x.data.materials]; d['uv']=[u.name for u in x.data.uv_layers]
        if c: a=[min(v[i] for v in c) for i in range(3)]; b=[max(v[i] for v in c) for i in range(3)]; d['min']=[round(v,3) for v in a]; d['max']=[round(v,3) for v in b]; lo=Vector(map(min,lo,a)); hi=Vector(map(max,hi,b))
    if x.type=='LIGHT': d['light']=(x.data.type,x.data.energy,list(x.data.color))
    o[x.name]=d
M={}
for m in bpy.data.materials:
    if m.node_tree:
        b=next((n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED'),None); M[m.name]=dict(nodes=[n.type for n in m.node_tree.nodes][:14],tex=[n.image.name for n in m.node_tree.nodes if n.type=='TEX_IMAGE' and n.image])
        if b: M[m.name].update(col=[round(v,3) for v in b.inputs['Base Color'].default_value],rough=round(b.inputs['Roughness'].default_value,2),metal=b.inputs['Metallic'].default_value,emit=b.inputs['Emission Strength'].default_value,trans=b.inputs['Transmission Weight'].default_value,linked=[i.name for i in b.inputs if i.is_linked])
json.dump(dict(obj=o,mat=M,img=[(i.name,list(i.size),bool(i.packed_file)) for i in bpy.data.images]),open(W+'info.json','w'))
sc=bpy.context.scene
for x in list(bpy.data.objects):
    if x.type in('CAMERA','LIGHT'): bpy.data.objects.remove(x)
c=(lo+hi)/2; R=(hi-lo).length
for w in list(bpy.data.worlds): bpy.data.worlds.remove(w)
w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.6,.65,.7,1)
l=bpy.data.objects.new('s',bpy.data.lights.new('s','SUN')); l.data.energy=3; l.rotation_euler=(.7,.3,.5); sc.collection.objects.link(l)
k=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(k); sc.camera=k; k.data.type='ORTHO'; k.data.ortho_scale=R*1.1; k.data.clip_end=1e4; k.data.clip_start=R*.001
sc.render.engine='BLENDER_EEVEE'; sc.render.resolution_x=700; sc.render.resolution_y=500; sc.render.image_settings.file_format='JPEG'
for n,d in dict(a=(1,-1,.7),b=(-1,1,.7),f=(1,0,0),g=(0,-1,0)).items():
    d=Vector(d).normalized(); k.location=c+d*R*3; k.rotation_euler=(-d).to_track_quat('-Z','Y').to_euler(); sc.render.filepath=W+'v_'+n+'.jpg'; bpy.ops.render.render(write_still=True)
