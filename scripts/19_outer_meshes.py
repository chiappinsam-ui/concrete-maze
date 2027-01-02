"""TRIALS: sculpts the Blades (giant curved fins) and the Tide (black stone columns that sink and rise).
python 19_outer_meshes.py <project> <outdir>   (needs bpy; run after 17)"""
import sys,os,json
SRC,OUT=sys.argv[1:3]; KIT=''
s17=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'17_washdown_meshes.py')).read().replace("SRC,KIT,OUT=sys.argv[1:4]; ","")
exec(s17[:s17.index("# ---- the rim")])
def co_(me): c=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',c); return c.reshape(-1,3).astype(float)
# a fin: bowed along its length, sweeping up from a low tail to a high prow
for v,t,L,h,rad,seed in(('A','A',46.,62.,58.,1),('B','B',30.,44.,-40.,2)):
    H=h; D_=2.4; me=block('SM_Blade_'+v,L,D_,h,t,seed*5,res=.26,style='wall',chip=.10,seed=1400+seed); c=co_(me)
    top=lambda x:.40+.60*np.clip((x+L/2)/L,0,1)**1.5
    c[:,1]*=1-.45*np.clip(c[:,2]/h,0,1); c[:,2]=np.where(c[:,2]>0,c[:,2]*top(c[:,0]),c[:,2]); c[:,1]+=c[:,0]**2/(2*rad); c[:,0]+=.10*np.clip(c[:,2],0,None)*np.clip((c[:,0]+L/2)/L,0,1)
    me.vertices.foreach_set('co',c.astype(np.float32).ravel()); me.update(); made.append(me); BOX[me.name]=[]
    for k in range(14):
        a,b=-L/2+L*k/14,-L/2+L*(k+1)/14; y=sorted((a*a/(2*rad),b*b/(2*rad))); BOX[me.name].append([[a,y[0]-D_/2,-.4],[b,y[1]+D_/2,float(h*top(np.array(a)))]])
# a run of six-sided columns, one square long
for v,seed in(('A',11),('B',12),('C',13)):
    r=np.random.default_rng(seed); b=Build(); lo=99
    for row,(y,n,hh) in enumerate(((0,7,(15,23)),(2.1,6,(6,14)),(-2.1,6,(4,11)))):
        for k in range(n):
            if row and r.random()<.35: continue
            z=r.uniform(*hh); lo=min(lo,z) if not row else lo; R=1.40; x=(k-(n-1)/2)*2.425
            f0=len(b.bm.faces); q=bmesh.ops.create_cone(b.bm,cap_ends=True,segments=6,radius1=R,radius2=R*.985,depth=z+.5,matrix=Matrix.Translation((x,y,z/2-.25))@Matrix.Rotation(r.uniform(-.03,.03),4,'Z')@Matrix.Rotation(pi/6*0,4,'Z'))
            vs=q['verts']; tl=(r.uniform(-.12,.12),r.uniform(-.12,.12))
            for w in vs:
                if w.co.z>1: w.co.z+=(w.co.x-x)*tl[0]+(w.co.y-y)*tl[1]
            es=list({e for w in vs for e in w.link_edges}); fs={f for w in vs for f in w.link_faces}; b._fin(fs,'M_Tide'); g=bmesh.ops.bevel(b.bm,geom=es,offset=.07,segments=2,affect='EDGES',profile=.5); b._fin(g['faces'],'M_Tide')
            for z0 in np.arange(r.uniform(1.5,3),z-1,r.uniform(2.2,3.6)):                          # the joints basalt splits along
                nv=len(b.bm.verts); b.lathe([(R*.985,z0-.09),(R*1.012,z0-.03),(R*1.012,z0+.03),(R*.985,z0+.09)],'M_Tide',(x,y,0),6); b.bm.verts.ensure_lookup_table(); bmesh.ops.rotate(b.bm,verts=b.bm.verts[nv:],cent=(x,y,0),matrix=Matrix.Rotation(pi/6,3,'Z'))
    b.boxes=[[[-8.5,-1.35,-.4],[8.5,1.35,lo]],[[-7.2,-3.2,-.4],[7.2,3.2,4.]]]; b.done('SM_Tide_'+v)
old=json.load(open(OUT+'/meshes_works.json')); info={k:v for k,v in old.items() if k.startswith(('SM_Kit','SM_WorksRim'))}
for me in made:
    n=me.name; me.set_sharp_from_angle(angle=math.radians(38)); o=bpy.data.objects.new(n,me); sc.collection.objects.link(o)
    for q in bpy.context.selected_objects: q.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o; bpy.ops.export_scene.gltf(filepath=OUT+'/'+n+'.glb',export_format='GLB',use_selection=True,export_materials='PLACEHOLDER',export_animations=False,export_tangents=False)
    c=co_(me); info[n]=dict(min=c.min(0).tolist(),max=c.max(0).tolist(),mats=[m.name for m in me.materials],polys=len(me.polygons),boxes=BOX[n]); print('##',n,len(me.polygons),os.path.getsize(OUT+'/'+n+'.glb')//1024,'KB',c.min(0).round(1),c.max(0).round(1),info[n]['mats'],flush=True)
json.dump(info,open(OUT+'/meshes_works.json','w'),indent=1); bpy.ops.wm.save_as_mainfile(filepath=OUT+'/outer_parts.blend')
