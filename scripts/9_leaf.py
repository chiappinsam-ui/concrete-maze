
import bpy,numpy as np
B='C:/Users/Sam/Documents/ConcreteMaze'; bpy.ops.wm.read_factory_settings(use_empty=True)
V=[(0,0,0),(-.42,.02,-.05),(-.52,.38,-.08),(-.24,.55,-.02),(0,1,-.1),(.24,.55,-.02),(.52,.38,-.08),(.42,.02,-.05),(0,.4,.06)]; F=[(8,0,1),(8,1,2),(8,2,3),(8,3,4),(8,4,5),(8,5,6),(8,6,7),(8,7,0)]
me=bpy.data.meshes.new('SM_Leaf'); me.from_pydata([(x*.075,(y-.45)*.075,z*.075) for x,y,z in V],[],F); c=me.color_attributes.new('Col','FLOAT_COLOR','POINT')
for i,d in enumerate(c.data): d.color=(.42+.02*i,.33,.13,1)
me.color_attributes.active_color=c; o=bpy.data.objects.new('SM_Leaf',me); bpy.context.scene.collection.objects.link(o); o.select_set(True)
bpy.ops.export_scene.gltf(filepath=B+'/export/ue/SM_Leaf.glb',export_format='GLB',use_selection=True,export_vertex_color='ACTIVE',export_active_vertex_color_when_no_material=True)
