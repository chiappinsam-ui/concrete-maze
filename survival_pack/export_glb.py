"""Writes every asset in SurvivalPack.blend as GLB, for Unreal.
Run:  blender -b SurvivalPack.blend --python export_glb.py
glb/<Category>/SM_Name.glb        the whole asset as one mesh
glb/<Category>/parts/SM_Name_Part.glb   separate parts, pivot at the joint (offsets are in manifest.json)
"""
import bpy, os
PARTS = {'Tools', 'Medical', 'Camp'}

def export(objs, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    for o in bpy.context.view_layer.objects: o.select_set(False)
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.gltf(filepath=path, export_format='GLB', use_selection=True, export_yup=True,
                              export_animations=False, export_vertex_color='MATERIAL', export_image_format='AUTO')

def run(out):
    sc, n = bpy.context.scene, 0
    for cat in [c for c in sc.collection.children if c.name != 'Stage']:
        for c in cat.children:
            meshes = [o for o in c.objects if o.type == 'MESH']
            tmp = []
            for o in meshes:                                   # whole asset
                q = o.copy(); q.data = o.data.copy(); q.parent = None
                m = o.matrix_world.copy(); m.translation -= c.instance_offset
                q.data.transform(m); q.matrix_world.identity(); sc.collection.objects.link(q); tmp.append(q)
            if len(tmp) > 1:
                for o in bpy.context.view_layer.objects: o.select_set(False)
                for q in tmp: q.select_set(True)
                bpy.context.view_layer.objects.active = tmp[0]; bpy.ops.object.join(); tmp = tmp[:1]
            tmp[0].name = c.name + '_x'; tmp[0].data.name = c.name
            export(tmp, f'{out}/{cat.name}/{c.name}.glb'); n += 1
            bpy.data.objects.remove(tmp[0])
            if cat.name in PARTS and len(meshes) > 1:          # separate parts
                for o in meshes:
                    q = bpy.data.objects.new(o.name + '_x', o.data); sc.collection.objects.link(q)
                    export([q], f'{out}/{cat.name}/parts/{o.name}.glb'); n += 1; bpy.data.objects.remove(q)
    return n

if __name__ == '__main__':
    print('exported', run(os.path.join(os.path.dirname(bpy.data.filepath), 'glb')))
