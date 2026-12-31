
import bpy,math
from mathutils import Matrix,Vector
W='C:/Users/Sam/Documents/ConcreteMaze/flashlight/'
ms=[o for o in bpy.data.objects if o.type=='MESH']; dg=bpy.context.evaluated_depsgraph_get(); new=[]
for o in ms: me=bpy.data.meshes.new_from_object(o.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg); me.transform(Matrix.Scale(5.0,4)@Matrix.Translation((0,-.55,0))@o.matrix_world); new.append((o.name,me))
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
L=[]
for n,me in new:
    if n in('FL_Core',): continue
    q=bpy.data.objects.new(n,me); bpy.context.scene.collection.objects.link(q); L.append(q)
    if not me.uv_layers: me.uv_layers.new(name='UVMap')
bpy.ops.object.select_all(action='DESELECT')
for q in L: q.select_set(True)
bpy.context.view_layer.objects.active=L[0]; bpy.ops.object.join(); o=bpy.context.view_layer.objects.active; o.name=o.data.name='SM_Flashlight'
bpy.context.scene.unit_settings.scale_length=.01
bpy.ops.export_scene.fbx(filepath=W+'SM_Flashlight.fbx',use_selection=True,object_types={'MESH'},mesh_smooth_type='FACE',use_mesh_modifiers=False,path_mode='STRIP',bake_anim=False)
z=[v.co for v in o.data.vertices]; print('## tris',sum(len(p.vertices)-2 for p in o.data.polygons),[min(v[i] for v in z) for i in range(3)],[max(v[i] for v in z) for i in range(3)],[m.name for m in o.data.materials])
