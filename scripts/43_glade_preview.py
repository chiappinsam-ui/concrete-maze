import bpy,math,json
B='C:/Users/Sam/Documents/ConcreteMaze/'; O=B+'export/ue/glade/'; T=B+'textures/glade/'
def mat(n):
    m=bpy.data.materials.get(n); m.use_nodes=True; t=m.node_tree; t.nodes.clear(); o=t.nodes.new('ShaderNodeOutputMaterial'); p=t.nodes.new('ShaderNodeBsdfPrincipled'); t.links.new(p.outputs[0],o.inputs[0]); k={'M_BarkOak':'BarkOak','M_BarkPine':'BarkPine','M_Rock':'Rock','M_Field':'Field'}.get(n); p.inputs['Roughness'].default_value=.8
    if k:
        i=t.nodes.new('ShaderNodeTexImage'); i.image=bpy.data.images.load(T+'T_%s_BC.jpg'%k,check_existing=True); t.links.new(i.outputs[0],p.inputs['Base Color']); q=t.nodes.new('ShaderNodeTexImage'); q.image=bpy.data.images.load(T+'T_%s_N.jpg'%k,check_existing=True); q.image.colorspace_settings.name='Non-Color'; nm=t.nodes.new('ShaderNodeNormalMap'); t.links.new(q.outputs[0],nm.inputs['Color']); t.links.new(nm.outputs[0],p.inputs['Normal'])
    else:
        a=t.nodes.new('ShaderNodeVertexColor'); a.layer_name='Color'; x=t.nodes.new('ShaderNodeVectorMath'); x.operation='MULTIPLY'; t.links.new(a.outputs[0],x.inputs[0]); t.links.new(a.outputs[0],x.inputs[1]); t.links.new(x.outputs[0],p.inputs['Base Color']); tr=t.nodes.new('ShaderNodeBsdfTranslucent'); t.links.new(x.outputs[0],tr.inputs[0]); mx=t.nodes.new('ShaderNodeMixShader'); mx.inputs[0].default_value=.35; t.links.new(p.outputs[0],mx.inputs[1]); t.links.new(tr.outputs[0],mx.inputs[2]); t.links.new(mx.outputs[0],o.inputs[0])
bpy.ops.wm.read_factory_settings(use_empty=True); S=bpy.context.scene; Mx={}
def put(n,x,y,r=0,s=1,z=0):
    if n not in Mx:
        bpy.ops.import_scene.gltf(filepath=O+n+'.glb'); o=[q for q in bpy.context.selected_objects if q.type=='MESH'][0]; bpy.context.view_layer.objects.active=o; bpy.ops.object.parent_clear(type='CLEAR_KEEP_TRANSFORM'); bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
        for i,sl in enumerate(o.material_slots):
            b=sl.material.name.split('.')[0]; sl.material=bpy.data.materials.get(b)
        Mx[n]=o.data; o.hide_render=True
    o=bpy.data.objects.new(n,Mx[n]); o.location=(x,y,z); o.rotation_euler=(0,0,r); o.scale=(s,s,s); S.collection.objects.link(o)
for i in(-1,0,1):
    for j in(0,1,2): put('SM_Field',i*12,j*12); 
    for j in(0,1): put('SM_Meadow_%d'%((i+j)%4),i*12,j*12)
for k,(n,x) in enumerate((('SM_Oak_0',-16),('SM_Beech_0',-9),('SM_Pine_0',-2.5),('SM_Oak_2',4.5),('SM_Beech_1',10),('SM_Pine_1',16))): put(n,x,17+(k%2)*3,k)
put('SM_DeadTree',21,15); put('SM_Oak_1',-24,20)
for k,(n,x,y) in enumerate((('SM_Rock_0',-6,4),('SM_Rock_1',-1,6.5),('SM_Rock_2',5,5),('SM_Rock_3',9.5,3),('SM_Rock_4',-12,7),('SM_Fern_0',1.8,1.5),('SM_Fern_1',-3.4,1.2),('SM_Bush_0',11,8),('SM_Bush_1',-8,9.5),('SM_Log_0',2,9.6),('SM_Sapling_0',7,9),('SM_Sapling_1',-5,10.5))): put(n,x,y,k)
for k,(x,y) in enumerate(((-.2,.2),(3.4,1.6),(-5,1),(.4,3))): put('SM_Stones_%d'%k,x,y)
for n in list(bpy.data.materials): 
    if '.' not in n.name: mat(n.name)
L=bpy.data.lights.new('s','SUN'); L.energy=4.5; L.angle=.01; o=bpy.data.objects.new('s',L); o.rotation_euler=(math.radians(48),0,math.radians(-38)); S.collection.objects.link(o)
w=bpy.data.worlds.new('w'); S.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.42,.60,.9,1); w.node_tree.nodes['Background'].inputs[1].default_value=.8
S.render.engine='CYCLES'; S.cycles.samples=40; S.cycles.use_denoising=True
try:
    P=bpy.context.preferences.addons['cycles'].preferences; P.compute_device_type='OPTIX'; P.get_devices(); [setattr(d,'use',True) for d in P.devices]; S.cycles.device='GPU'
except Exception as e: print(e)
S.render.resolution_x=1600; S.render.resolution_y=900; S.view_settings.view_transform='AgX'
C=bpy.data.cameras.new('c'); c=bpy.data.objects.new('c',C); S.collection.objects.link(c); S.camera=c
from mathutils import Vector
for i,(p,t,f) in enumerate((((0,-17,2.2),(0,10,8.5),22),((.5,-3.2,1.5),(-1.5,5,.7),26),((-7,10,1.6),(-10,19,6),20),((3.2,-1.2,1.0),(4.6,5,.9),30))):
    c.location=p; c.rotation_euler=(Vector(t)-Vector(p)).to_track_quat('-Z','Y').to_euler(); C.lens=f; S.render.filepath=O+'pv_%d.jpg'%i; S.render.image_settings.file_format='JPEG'; bpy.ops.render.render(write_still=True)
print('PV DONE')
