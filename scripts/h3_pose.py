
import bpy,sys,math
from mathutils import Vector,Euler,Matrix,Quaternion
n=sys.argv[sys.argv.index('--')+1]; W='C:/Users/Sam/Documents/ConcreteMaze/characters/work/'
sc=bpy.context.scene; ar=next(o for o in bpy.data.objects if o.type=='ARMATURE')
for w in list(bpy.data.worlds): bpy.data.worlds.remove(w)
w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.75,.8,.85,1); w.node_tree.nodes['Background'].inputs[1].default_value=.7
l=bpy.data.objects.new('s',bpy.data.lights.new('s','SUN')); l.data.energy=3; l.rotation_euler=(.8,.2,2.6); sc.collection.objects.link(l)
c=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(c); sc.camera=c; c.data.type='ORTHO'; c.data.ortho_scale=2.15
sc.render.engine='BLENDER_EEVEE'; sc.render.resolution_x=620; sc.render.resolution_y=820; sc.render.image_settings.file_format='JPEG'; sc.eevee.taa_render_samples=16
def rot(b,ax,deg):   # world-axis rotation about the joint
    p=ar.pose.bones[b]; bpy.context.view_layer.update(); M=p.matrix.copy(); h=M.to_translation(); p.matrix=Matrix.Translation(h)@Matrix.Rotation(math.radians(deg),4,ax)@Matrix.Translation(-h)@M; bpy.context.view_layer.update()
def clear():
    for p in ar.pose.bones: p.matrix_basis=Matrix()
def shot(k,d):
    c.location=Vector(d)*5+Vector((0,0,.93)); c.rotation_euler=(Vector((0,0,.93))-c.location).to_track_quat('-Z','Y').to_euler(); sc.render.filepath=W+n+'_pose_'+k+'.jpg'; bpy.ops.render.render(write_still=True)
clear(); shot('rest',(.6,1,.15))
# stride: thighs apart, knee folded, arms down and bent
for s,q,f in((1,'r',1),(-1,'l',-1)):
    rot('upperarm_'+q,'Y',s*(28 if n=='male' else 38)); rot('upperarm_'+q,'X',-38*f); rot('lowerarm_'+q,'X',85); rot('fingers_01_'+q,'X',40); rot('fingers_02_'+q,'X',50)
rot('thigh_r','X',-30); rot('calf_r','X',-75); rot('thigh_l','X',60); rot('calf_l','X',-70); rot('spine_01','X',-10)
shot('runf',(.35,1,.1)); shot('runs',(1,.0,.05)); shot('runb',(-.6,-1,.1)); shot('runl',(-1,.25,.05))
clear(); 
for q in 'lr': rot('thigh_'+q,'X',95); rot('calf_'+q,'X',-125)
rot('spine_01','X',-20); shot('crouch',(.8,.6,.1))
