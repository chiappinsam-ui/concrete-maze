
import bpy,json
o={}
for a in bpy.data.objects:
    if a.type=='ARMATURE':
        o['arm']=[a.name,list(a.scale),list(a.location),list(a.rotation_euler)]
        o['bones']=[(b.name,b.parent.name if b.parent else None,[round(v,3) for v in a.matrix_world@b.head_local],[round(v,3) for v in a.matrix_world@b.tail_local],b.use_deform) for b in a.data.bones]
        o['cons']=[(p.name,[c.type for c in p.constraints]) for p in a.pose.bones if p.constraints]
        o['posed']=[p.name for p in a.pose.bones if (p.matrix_basis.to_translation().length>1e-4 or p.matrix_basis.to_quaternion().angle>1e-3)]
        o['pose_position']=a.data.pose_position
    if a.type=='MESH':
        w=[a.matrix_world@v.co for v in a.data.vertices]
        o[a.name]=dict(n=len(w),tri=sum(len(p.vertices)-2 for p in a.data.polygons),min=[round(min(v[i] for v in w),3) for i in range(3)],max=[round(max(v[i] for v in w),3) for i in range(3)],mods=[m.type for m in a.modifiers],vg=len(a.vertex_groups),mats=[m.name for m in a.data.materials],sk=[k.name for k in a.data.shape_keys.key_blocks] if a.data.shape_keys else [])
json.dump(o,open(r'C:/Users/Sam/Documents/ConcreteMaze/janitor/info.json','w'))
