# The land as sixteen meshes, small grass tiles that can lean with it, and the TRIALS sign. blender --background --factory-startup --python 47_land_meshes.py
import bpy,os,sys,json,math,numpy as np
B='C:/Users/Sam/Documents/ConcreteMaze'; ONLY='signonly' in sys.argv; sys.argv=[sys.argv[0],'--','none']
src=open(B+'/scripts/42_glade_meshes.py').read(); cutat=src.index('for n,f in JOB.items():'); exec(src[:cutat]); INFO.clear()
# ---- grass, same as the big patches but three metres wide
if not ONLY:
    P=((1,.25,.55,5,20),(2,.21,.60,8,14),(3,.28,.50,3,28),(4,.20,.70,6,10),(5,.26,.60,10,18),(6,.23,.65,2,24))
    for k,(sd,hi,cl,fl,se) in enumerate(P): grass('SM_Tuft_%d'%k,sd+20,4700,hi,cl,fl,se,1.62)
    for k,(sd,n,hi,cl) in enumerate(((5,950,.19,1.1),(6,740,.22,1.2),(7,1150,.17,1.0))): grass('SM_WoodTuft_%d'%k,sd+30,n,hi,cl,1,2,1.62)
    # ---- the land
    N=689; HB=np.fromfile(B+'/export/ue/land_mesh.f32','f4').reshape(2,N,N); H,BR=HB; S=516./688; gx,gy=np.gradient(H,S); NN=nz(np.stack([-gx,-gy,np.ones_like(H)],-1)); t=-258+np.arange(N)*S; C=172
    for a in range(4):
        for b in range(4):
            i0,j0=a*C,b*C; cx,cy=-258+(a+.5)*129,-258+(b+.5)*129; I,J=np.meshgrid(np.arange(C+1),np.arange(C+1),indexing='ij'); V=np.stack([t[i0+I]-cx,t[j0+J]-cy,H[i0+I,j0+J]],-1).reshape(-1,3); nr=NN[i0+I,j0+J].reshape(-1,3); col=np.repeat(np.sqrt(BR[i0+I,j0+J]).reshape(-1,1),3,1)
            i,j=np.meshgrid(np.arange(C),np.arange(C),indexing='ij'); q=i*(C+1)+j; g=G(); g.add(V,np.stack([q,q+C+1,q+C+2,q+1],-1),V[:,:2]/5.,col,0,nr)
            # closed underneath, so the light knows it is solid ground
            e=64.5; z=-1.2; U=np.array([[-e,-e,z],[e,-e,z],[e,e,z],[-e,e,z]]); g.add(U,np.array([[0,3,2,1]]),U[:,:2]/5.,(0,0,0),0)
            edge=[np.arange(C+1)*(C+1),np.arange(C+1)*(C+1)+C,np.arange(C+1),C*(C+1)+np.arange(C+1)]
            for m,(k,fl) in enumerate(zip(edge,(1,0,0,1))):
                T=V[k]; D=T.copy(); D[:,2]=z; n=len(k); W=np.concatenate([T,D]); r=np.arange(n-1); F=np.stack([r,r+1,r+n+1,r+n],-1); g.add(W,F if fl==0 else F[:,::-1],W[:,:2]/5.,(0,0,0),0)
            save('SM_Land_%d'%(a*4+b),g,['M_Field'])
    for k in INFO:
        if 'Land' in k: INFO[k]['trimesh']=1
    json.dump(INFO,open(O+'meshes_glade_land.json','w'),indent=1)
# ---- the sign: a plate across each door and letters standing proud of it
import bmesh
from mathutils import Vector
SG={}
def mat(n): return bpy.data.materials.get(n) or bpy.data.materials.new(n)
f=bpy.data.fonts.load(B+'/Unreal/ConcreteMaze/Content/Maze/UI/MazeStencil-Black.ttf')
def box(bm,c,h,mi,e=.012):
    b=bmesh.new(); bmesh.ops.create_cube(b,size=2); [setattr(v,'co',Vector((v.co.x*h[0]+c[0],v.co.y*h[1]+c[1],v.co.z*h[2]+c[2]))) for v in b.verts]; bmesh.ops.bevel(b,geom=list(b.edges),offset=min(e,min(h)*.4),segments=1,affect='EDGES'); [setattr(q,'material_index',mi) for q in b.faces]; m=bpy.data.meshes.new('t'); b.to_mesh(m); b.free(); bm.from_mesh(m); bpy.data.meshes.remove(m)
for leaf,word in(('R','TRI'),('L','ALS')):                              # from inside, the right-hand door is on your left
    bm=bmesh.new(); Z0,Z1=4.66,8.54; x=0.
    bpy.ops.import_scene.gltf(filepath=O+'SM_DoorSteelB_%s.glb'%leaf); o=next(q for q in bpy.context.selected_objects if q.type=='MESH'); bpy.context.view_layer.objects.active=o; bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    names=[m.name.split('.')[0] if m else 'M_Steel' for m in o.data.materials]; mats=[mat(n) for n in names]; bm.from_mesh(o.data); bpy.data.objects.remove(o)
    for n in('M_SignBoard','M_SignLetter','M_Steel'):
        if n not in names: names.append(n)
    ix=names.index; box(bm,(x,1.285,(Z0+Z1)/2),(1.985,.030,(Z1-Z0)/2),ix('M_SignBoard'),.02)
    cu=bpy.data.curves.new('w','FONT'); cu.font=f; cu.body=word; cu.size=3; cu.extrude=.035; cu.bevel_depth=.012; cu.bevel_resolution=1; cu.resolution_u=8; to=bpy.data.objects.new('w',cu); bpy.context.collection.objects.link(to); bpy.context.view_layer.update(); me=bpy.data.meshes.new_from_object(to.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    c=np.empty(len(me.vertices)*3,'f4'); me.vertices.foreach_get('co',c); c=c.reshape(-1,3); mn,mx=c.min(0),c.max(0); W_,H_=3.08,3.24; d=-.17 if leaf=='R' else .17
    for v in me.vertices: p=v.co; X=(p.x-(mn[0]+mx[0])/2)/(mx[0]-mn[0])*W_; Y=(p.y-mn[1])/(mx[1]-mn[1])*H_; v.co=(x+d-X,1.330+p.z*.62,Z0+.32+Y)
    for p in me.polygons: p.material_index=ix('M_SignLetter')
    bm.from_mesh(me); bpy.data.objects.remove(to)
    for z in(Z0+.10,Z1-.10):
        for k in range(9): box(bm,(x-1.8+k*.45,1.322,z),(.035,.018,.035),ix('M_Steel'),.01)
    bm.normal_update(); nm='SM_DoorSteelT_'+leaf; m=bpy.data.meshes.new(nm); uv=bm.loops.layers.uv.verify()
    for q in bm.faces:
        if names[q.material_index].startswith('M_Sign'):
            for l in q.loops: l[uv].uv=(l.vert.co.x/4,l.vert.co.z/4)
    bmesh.ops.triangulate(bm,faces=[q for q in bm.faces if len(q.verts)>4]); bm.to_mesh(m); bm.free(); [m.materials.append(mat(n)) for n in names]; o=bpy.data.objects.new(nm,m); bpy.context.collection.objects.link(o); [q.select_set(False) for q in bpy.context.selected_objects]; o.select_set(True); bpy.context.view_layer.objects.active=o
    bpy.ops.export_scene.gltf(filepath=O+nm+'.glb',export_format='GLB',use_selection=True,export_materials='EXPORT',export_animations=False); c=np.empty(len(m.vertices)*3,'f4'); m.vertices.foreach_get('co',c); c=c.reshape(-1,3); SG[nm]=dict(min=c.min(0).tolist(),max=c.max(0).tolist(),mats=names,boxes=[]); print('MESH',nm,c.min(0).round(2),c.max(0).round(2)); o.location.x=(3.94 if leaf=='R' else 0)
json.dump(SG,open(O+'meshes_glade_sign.json','w'),indent=1)
sc=bpy.context.scene; sc.render.engine='BLENDER_WORKBENCH'; sh=sc.display.shading; sh.light='STUDIO'; sh.color_type='MATERIAL'; sh.show_cavity=True; sh.show_shadows=True; sh.show_backface_culling=True; sc.render.resolution_x=1100; sc.render.resolution_y=800; sc.render.image_settings.file_format='JPEG'
for k,c in(('M_Steel',(.3,.25,.22,1)),('M_SignBoard',(.03,.03,.035,1)),('M_SignLetter',(1,.33,.03,1)),('M_Slot',(0,0,0,1))): mat(k).diffuse_color=c
for q in bpy.data.objects:
    if not q.name.startswith('SM_DoorSteelT'): q.hide_render=True
cd=bpy.data.cameras.new('c'); cam=bpy.data.objects.new('c',cd); sc.collection.objects.link(cam); sc.camera=cam; cam.location=(3.2,13,3.5); cd.lens=40; cam.rotation_euler=(Vector((1.97,1.3,6.4))-cam.location).to_track_quat('-Z','Y').to_euler(); sc.render.filepath=O+'pv_sign.jpg'; bpy.ops.render.render(write_still=True); print('ALL DONE')
