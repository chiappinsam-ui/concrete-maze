
import bpy,sys,math
from mathutils import Vector
n=sys.argv[sys.argv.index('--')+1]; sc=bpy.context.scene
for o in list(bpy.data.objects):
    if o.type in('LIGHT','CAMERA'): bpy.data.objects.remove(o)
    elif o.type=='MESH' and not o.name.startswith(('HZ_','GM_','GasMask','Arms')): o.hide_render=True
pr=bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type='OPTIX'; pr.get_devices()
for d in pr.devices: d.use=d.type=='OPTIX'
sc.render.engine='CYCLES'; sc.cycles.device='GPU'; sc.cycles.samples=32; sc.cycles.use_denoising=True; sc.render.resolution_x=700; sc.render.resolution_y=900; sc.render.film_transparent=False
w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.5,.55,.6,1); w.node_tree.nodes['Background'].inputs[1].default_value=.7
s=bpy.data.objects.new('s',bpy.data.lights.new('s','SUN')); s.data.energy=3; sc.collection.objects.link(s); s.rotation_euler=(math.radians(50),0,math.radians(150))
c=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(c); sc.camera=c; c.data.type='ORTHO'; c.data.ortho_scale=3.3
sc.view_settings.view_transform='AgX'; sc.render.image_settings.file_format='JPEG'
for k,(d,t,z) in dict(front=((0,1,0),(0,0,1.4),3.3),side=((1,0,0),(0,0,1.4),3.3),back=((0,-1,0),(0,0,1.4),3.3),hand=((-.4,1,.1),(.92,.06,1.45),.9),face=((-.5,1,0),(0,.1,2.5),1.0)).items():
    t=Vector(t); c.location=t+Vector(d).normalized()*8; c.rotation_euler=(t-c.location).to_track_quat('-Z','Y').to_euler(); c.data.ortho_scale=z; sc.render.filepath='C:/Users/Sam/Documents/ConcreteMaze/characters/work/%s_%s.jpg'%(n,k); bpy.ops.render.render(write_still=True)
