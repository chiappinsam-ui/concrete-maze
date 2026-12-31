
import bpy,json,sys,math
from mathutils import Vector
n=sys.argv[sys.argv.index('--')+1]; o={}
sc=bpy.context.scene; o['scenes']=[s.name for s in bpy.data.scenes]; o['units']=[sc.unit_settings.system,sc.unit_settings.scale_length]; o['engine']=sc.render.engine
L=[]
for q in bpy.data.objects:
    d=dict(n=q.name,t=q.type,par=q.parent.name if q.parent else None,hide=[q.hide_viewport,q.hide_render,q.hide_get() if q.name in bpy.context.view_layer.objects else 'notinlayer'],loc=[round(v,3) for v in q.matrix_world.translation],scale=[round(v,3) for v in q.matrix_world.to_scale()],rot=[round(math.degrees(v),1) for v in q.matrix_world.to_euler()],mods=[(m.type,m.name,getattr(m,'levels',None),getattr(getattr(m,'object',None),'name',None)) for m in q.modifiers])
    if q.type=='MESH':
        me=q.data; bb=[q.matrix_world@Vector(c) for c in q.bound_box]; d.update(v=len(me.vertices),f=len(me.polygons),min=[round(min(b[i] for b in bb),3) for i in range(3)],max=[round(max(b[i] for b in bb),3) for i in range(3)],mats=[m.name if m else None for m in me.materials],uv=[u.name for u in me.uv_layers],vg=len(q.vertex_groups),sk=len(me.shape_keys.key_blocks) if me.shape_keys else 0,col=[c.name for c in me.color_attributes])
        ev=q.evaluated_get(bpy.context.evaluated_depsgraph_get()); d['ev']=len(ev.data.polygons)
    if q.type=='ARMATURE': d['bones']=[(b.name,b.parent.name if b.parent else None,[round(v,3) for v in q.matrix_world@b.head_local],[round(v,3) for v in q.matrix_world@b.tail_local]) for b in q.data.bones]
    L.append(d)
o['obj']=L; o['actions']=[a.name for a in bpy.data.actions]; o['images']=[(i.name,list(i.size),bool(i.packed_file),i.filepath[-60:]) for i in bpy.data.images]
o['mats']=[(m.name,m.users,[(x.type,x.name) for x in m.node_tree.nodes][:14] if m.node_tree else None) for m in bpy.data.materials]; o['texts']=[t.name for t in bpy.data.texts]
json.dump(o,open('C:/Users/Sam/Documents/ConcreteMaze/characters/work/%s.json'%n,'w'))
