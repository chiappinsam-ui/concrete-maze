"""TRIALS: sculpts the Spans (tall thin pale walls of the open honeycomb maze) and the Shutters (slate plates that swing, slide and sink).
python 21_spans_meshes.py <project> <outdir>   (needs bpy; run after 17)"""
import sys,os,json
SRC,OUT=sys.argv[1:3]; KIT=''
s17=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'17_washdown_meshes.py')).read().replace("SRC,KIT,OUT=sys.argv[1:4]; ","")
exec(s17[:s17.index("# ---- the rim")])
def co_(me): c=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',c); return c.reshape(-1,3).astype(float)
def setco(me,c): me.vertices.foreach_set('co',c.astype(np.float32).ravel()); me.update()
for v,t,seed,bite in(('A','A',1,0),('B','B',2,0),('C','A',3,17)):
    H=58.; me=block('SM_Span_'+v,20.4,1.7,58.,t,seed*4,res=.2,style='wall',chip=.10,seed=1500+seed); c=co_(me); r=np.random.default_rng(seed); p=r.uniform(0,6.28,4)
    x=c[:,0]; top=58-1.2*(1+np.sin(x*.55+p[0]))-.5*(1+np.sin(x*1.9+p[1]))-.25*(1+np.sin(x*5+p[2]))
    if bite: top=np.minimum(top,58-bite*np.clip((x+4+.8*np.sin(x*2.3)+.5*np.sin(x*6))/9,0,1))          # a corner has come away
    c[:,2]=np.minimum(c[:,2],top-.12*np.abs(c[:,1])); setco(me,c)
    for i,m in enumerate(me.materials):
        if m.name.startswith('M_Concrete'): me.materials[i]=M('M_Span'+m.name[-1])
    made.append(me); BOX[me.name]=[[[-10.2,-.85,-.4],[10.2,.85,58-bite-3]]]
for v,hs,seed in(('A',(25,21,23),5),('B',(20,25,22),6)):
    bm=bmesh.new(); ms=[]
    for k,(x0,y0,h) in enumerate(zip((-5.55,0,5.55),(-.42,.42,-.42),hs)):
        H=30.; me=block('sh%s%d'%(v,k),6.4,.95,float(h),'B',seed*3+k*5,res=.13,style='plain',chip=.05,seed=1600+seed*3+k); c=co_(me)
        q=np.clip(np.abs(c[:,0])/3.2,0,1); f=1-.17*(1-np.sqrt(np.clip(1-(q*.985)**2,0,1))); c[:,2]=np.where(c[:,2]>0,c[:,2]*f,c[:,2]); c[:,1]*=1-.35*np.clip(c[:,2]/h,0,1); c+=[x0,y0,0]; setco(me,c); bm.from_mesh(me)
    me=bpy.data.meshes.new('SM_Shutter_'+v); bm.to_mesh(me); bm.free(); me.materials.append(M('M_Slate')); me.materials.append(M('M_Slate')); made.append(me); BOX[me.name]=[[[-8.7,-.95,-.4],[8.7,.95,17]]]
old=json.load(open(OUT+'/meshes_works.json')); info={k:v for k,v in old.items() if k.startswith('SM_Kit')}
for me in made:
    n=me.name; me.set_sharp_from_angle(angle=math.radians(38)); o=bpy.data.objects.new(n,me); sc.collection.objects.link(o)
    for q in bpy.context.selected_objects: q.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o; bpy.ops.export_scene.gltf(filepath=OUT+'/'+n+'.glb',export_format='GLB',use_selection=True,export_materials='PLACEHOLDER',export_animations=False,export_tangents=False)
    c=co_(me); info[n]=dict(min=c.min(0).tolist(),max=c.max(0).tolist(),mats=[m.name for m in me.materials],polys=len(me.polygons),boxes=BOX[n]); print('##',n,len(me.polygons),os.path.getsize(OUT+'/'+n+'.glb')//1024,'KB',c.min(0).round(1),c.max(0).round(1),info[n]['mats'],flush=True)
json.dump(info,open(OUT+'/meshes_works.json','w'),indent=1); bpy.ops.wm.save_as_mainfile(filepath=OUT+'/spans_parts.blend')
