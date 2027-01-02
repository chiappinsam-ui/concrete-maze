# Icons for the survival pack, lit like the rest of the pack screen. blender -b SurvivalPack.blend -P icons.py -- <out folder> <samples> [names]
import bpy,math,os,sys,json,numpy as np
from mathutils import Vector,Matrix
from bpy_extras.object_utils import world_to_camera_view as wcv
A=sys.argv[sys.argv.index('--')+1:]; OUT=A[0]; SPP=int(A[1]); ONLY=A[2].split(',') if len(A)>2 else None; os.makedirs(OUT,exist_ok=True)
src={}
for cat in bpy.context.scene.collection.children:
    if cat.name=='Stage': continue
    for c in cat.children: src[c.name.replace('SM_','',1)]=(cat.name,c)
S=bpy.data.scenes.new('icons'); bpy.context.window.scene=S if bpy.context.window else S
S.render.engine='CYCLES'; S.cycles.samples=SPP; S.cycles.use_denoising=True; S.render.film_transparent=True; S.cycles.film_transparent_glass=True
P=bpy.context.preferences.addons['cycles'].preferences; P.compute_device_type='OPTIX'; P.get_devices()
for x in P.devices: x.use=x.type=='OPTIX'
S.cycles.device='GPU'; S.view_settings.view_transform='AgX'
for l in ('AgX - Medium High Contrast','Medium High Contrast'):
    try: S.view_settings.look=l; break
    except Exception: pass
S.render.image_settings.file_format='PNG'; S.render.image_settings.color_mode='RGBA'; S.render.resolution_x=S.render.resolution_y=1024; S.render.use_persistent_data=True
w=bpy.data.worlds.new('w'); S.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.60,.68,.78,1); w.node_tree.nodes['Background'].inputs[1].default_value=.42
def area(loc,to,size,p,col=(1,1,1)):
    l=bpy.data.lights.new('l','AREA'); l.energy=p; l.size=size; l.color=col; o=bpy.data.objects.new('l',l); S.collection.objects.link(o); o.location=loc; o.rotation_euler=(Vector(to)-Vector(loc)).to_track_quat('-Z','Y').to_euler()
area((-3.2,-3.6,5.2),(0,0,.9),1.5,420,(1,.92,.80)); area((3.6,-1.2,2.6),(0,0,.9),1.2,150,(.70,.83,1.)); area((.4,-5.,1.6),(0,0,.9),3.,60); area((-2.6,.7,2.2),(0,0,1.),.8,90,(1,.85,.65))
def slab(n,s):
    me=bpy.data.meshes.new(n); x,y,z=[k/2 for k in s]; me.from_pydata([(a*x,b*y,c*z) for a in(-1,1) for b in(-1,1) for c in(-1,1)],[],[(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)]); o=bpy.data.objects.new(n,me); S.collection.objects.link(o); m=bpy.data.materials.new(n); m.use_nodes=True; me.materials.append(m); o.is_shadow_catcher=True; return o
wall=slab('wall',(14,.1,14)); floor=slab('floor',(14,10,.1))
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c')); S.collection.objects.link(cam); cam.data.lens=150; S.camera=cam
YAW=dict(Axe=0,Hatchet=0,Knife=0,Machete=0,Hammer=0,Mallet=0,Pickaxe=0,Hoe=70,Shovel=80,Rake=75,Pitchfork=80,Sickle=0,HandSaw=0,BowAndArrow=0,Spear=0,Backpack=25,Scarecrow=20,Wheelbarrow=35)
log=[]
for n,(cat,c) in src.items():
    if ONLY and n not in ONLY: continue
    e=bpy.data.objects.new('i',None); e.instance_type='COLLECTION'; e.instance_collection=c; S.collection.objects.link(e); S.view_layers[0].update()
    vs=[]; off=c.instance_offset
    for o in c.all_objects:
        if o.type=='MESH':
            a=np.empty(len(o.data.vertices)*3); o.data.vertices.foreach_get('co',a); a=a.reshape(-1,3); a=a[::max(1,len(a)//4000)]; M=np.array(o.matrix_world); vs.append(a@M[:3,:3].T+M[:3,3]-np.array(off))
    V=np.vstack(vs); lo,hi=V.min(0),V.max(0); sz=hi-lo; long=max(sz); up=sz[2]>2.3*max(sz[0],sz[1]) and sz[2]<2.2 and cat in('Tools','Camp','Wood','Medical') or n=='Sickle'
    k=1.9/long; yaw=math.radians(YAW.get(n,0 if up else 28 if sz[0]>1.6*sz[1] else 25)); R=Matrix.Rotation(yaw,4,'Z')
    if up: R=Matrix.Rotation(math.radians(38),4,'Y')@R
    ctr=Vector((lo+hi)/2); X=np.array((R@Matrix.Scale(k,4)@Matrix.Translation(-ctr)))
    W=V@X[:3,:3].T+X[:3,3]; dz=-W[:,2].min(); W[:,2]+=dz; e.matrix_world=Matrix.Translation((0,0,dz))@Matrix(X); e.scale=e.scale
    # the empty places the collection's offset at its own origin
    wall.location=(0,W[:,1].max()+(.10 if up else .35),2); floor.location=(0,0,-.05); floor.hide_render=up
    mid=Vector(((W[:,0].min()+W[:,0].max())/2,0,(W[:,2].min()+W[:,2].max())/2)); el=math.radians(3 if up else 13)
    d=9.
    for _ in range(5):
        cam.location=mid+Vector((0,-d*math.cos(el),d*math.sin(el))); cam.rotation_euler=(mid-cam.location).to_track_quat('-Z','Y').to_euler(); S.view_layers[0].update()
        q=np.array([wcv(S,cam,Vector(v))[:2] for v in W[::max(1,len(W)//700)]]); a,b=q.min(0),q.max(0); ext=max(b-a); r=cam.matrix_world.to_3x3(); half=math.tan(cam.data.angle/2)*d
        mid+=r@Vector((((a+b)[0]/2-.5)*2*half,((a+b)[1]/2-.5)*2*half,0)); d*=ext/.80
    f=os.path.join(OUT,'T_Pack_%s.png'%n); S.render.filepath=f; bpy.ops.render.render(write_still=True,scene=S.name); bpy.data.objects.remove(e)
    # trim the faint square the shadow leaves, and stand everything on the same line
    im=bpy.data.images.load(f); N=im.size[0]; a=np.empty(N*N*4,'f'); im.pixels.foreach_get(a); a=a.reshape(N,N,4)[::-1].copy(); al=a[...,3]
    ring=np.concatenate([al[:6].ravel(),al[:,:6].ravel(),al[:,-6:].ravel()]); b0=min(.5,np.percentile(ring,90)+.02); y,x=np.mgrid[0:N,0:N]/(N-1.)*2-1; v=np.clip((1-np.maximum(abs(x),abs(y)))/.16,0,1); v=v*v*(3-2*v)
    sh=np.clip((al-b0)/(1-b0),0,1)*v; kk=np.clip((al-.80)/.12,0,1); a[...,3]=sh*(1-kk)+al*kk; rows=np.where((a[...,3]>.84).sum(1)>5)[0]
    if len(rows):
        dn=int(round(.92*N))-rows.max(); g=np.zeros_like(a)
        if dn>=0: g[dn:]=a[:N-dn]
        else: g[:dn]=a[-dn:]
        a=g
    a[a[...,3]<=0]=(.08,.075,.067,0); im.pixels.foreach_set(a[::-1].ravel()); im.filepath_raw=f; im.file_format='PNG'; im.save(); bpy.data.images.remove(im); log.append(n); print('@@',n,len(log),flush=True)
print('@@ ALL',len(log),flush=True)
