
import bpy,json,os
B='C:/Users/Sam/Documents/ConcreteMaze'
for o in list(bpy.data.objects):
    if o.name=='Haze' or o.type in('LIGHT','CAMERA') or o.name.startswith('OuterGrass'): bpy.data.objects.remove(o)
bpy.context.scene.frame_set(1)
os.makedirs(B+'/export/gltf',exist_ok=True)
bpy.ops.export_scene.gltf(filepath=B+'/export/gltf/ConcreteMaze.gltf',export_format='GLTF_SEPARATE',export_texture_dir='textures',export_animations=True,export_animation_mode='SCENE',export_apply=False,export_yup=True)
j=json.load(open(B+'/export/gltf/ConcreteMaze.gltf')); print('## export nodes',len(j['nodes']),'meshes',len(j['meshes']),'mats',[m['name'] for m in j['materials']],'imgs',len(j.get('images',[])),'anims',len(j.get('animations',[])),'channels',sum(len(a['channels']) for a in j.get('animations',[])),flush=True)
