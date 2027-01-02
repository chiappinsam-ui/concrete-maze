"""TRIALS: the floor sheet.  python 23_floor_mesh.py <outdir>   (needs bpy)"""
import bpy,json,sys
OUT=sys.argv[1]; bpy.ops.wm.read_factory_settings(use_empty=True); N=6; q=90/N; V=[(-45+q*i,-45+q*j,0) for j in range(N+1) for i in range(N+1)]; F=[(j*(N+1)+i,j*(N+1)+i+1,(j+1)*(N+1)+i+1,(j+1)*(N+1)+i) for j in range(N) for i in range(N)]
me=bpy.data.meshes.new('SM_Floor'); me.from_pydata(V,[],F); L=me.uv_layers.new()
for l,u in zip(me.loops,L.data): c=me.vertices[l.vertex_index].co; u.uv=(c.x/4,c.y/4)
me.materials.append(bpy.data.materials.new('M_Floor')); o=bpy.data.objects.new('SM_Floor',me); bpy.context.scene.collection.objects.link(o); o.select_set(True); bpy.context.view_layer.objects.active=o
bpy.ops.export_scene.gltf(filepath=OUT+'/SM_Floor.glb',export_format='GLB',use_selection=True,export_materials='PLACEHOLDER',export_animations=False)
p=OUT+'/meshes_works.json'; d=json.load(open(p)); d['SM_Floor']=dict(min=[-45,-45,0],max=[45,45,0],mats=['M_Floor'],polys=len(F),boxes=[]); json.dump(d,open(p,'w'),indent=1)
