
import bpy
from mathutils import Vector
sc=bpy.context.scene
for w in list(bpy.data.worlds): bpy.data.worlds.remove(w)
w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.05,.055,.06,1); w.node_tree.nodes['Background'].inputs[1].default_value=.6
for e,r in((4.5,(.9,.1,2.5)),(2.5,(1.3,0,-2.2))): l=bpy.data.objects.new('s',bpy.data.lights.new('s','SUN')); l.data.energy=e; l.rotation_euler=r; sc.collection.objects.link(l)
ar=next(o for o in bpy.data.objects if o.type=='ARMATURE')
if ar.animation_data: ar.animation_data.action=None
for p in ar.pose.bones: p.matrix_basis.identity()
c=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(c); sc.camera=c; c.data.lens=70; t=Vector((0,.05,1.635)); d=Vector((.28,1,.02)).normalized(); c.location=t+d*1.25; c.rotation_euler=(-d).to_track_quat('-Z','Y').to_euler()
sc.render.engine='BLENDER_EEVEE'; sc.render.resolution_x=sc.render.resolution_y=512; sc.render.film_transparent=False; sc.view_settings.view_transform='AgX'; sc.render.image_settings.file_format='PNG'; sc.render.filepath='C:/Users/Sam/Documents/ConcreteMaze/installer/icon.png'; bpy.ops.render.render(write_still=True)
