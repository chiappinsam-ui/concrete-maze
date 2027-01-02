import unreal,json,os,math,traceback,shutil
B='C:/Users/Sam/Documents/ConcreteMaze'; O=B+'/export/ue'; G='/Game/Maze'
L=lambda *a: unreal.log('BIGBUILD '+' '.join(str(x) for x in a))
eal=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools()
def main():
    info=json.load(open(O+'/big/meshes_big.json')); old=json.load(open(O+'/meshes.json')); scene=json.load(open(O+'/scene_big3.json')); BLD=json.load(open(O+'/boulders.json'))
    sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    les=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas=unreal.get_editor_subsystem(unreal.EditorActorSubsystem); mp=G+'/Maps/Maze'
    miss=[n for n in info if not eal.does_asset_exist(G+'/Meshes/'+n)]
    if miss:
        ts=[]
        for n in miss:
            t=unreal.AssetImportTask(); t.filename=O+'/big/'+n+'.glb'; t.destination_path=G+'/ImportTmp'; t.automated=True; t.replace_existing=True; t.save=False
            try: t.set_editor_property('async_',False)
            except Exception: pass
            ts.append(t)
        tools.import_asset_tasks(ts); found={}
        for p in eal.list_assets(G+'/ImportTmp',True):
            a=unreal.load_asset(p.split('.')[0])
            if isinstance(a,unreal.StaticMesh): found[a.get_name()]=p.split('.')[0]
        L('imported',len(found))
        for n in miss:
            k=found.get(n) or next((v for q,v in found.items() if n in q or n in v),None)
            if not k: L('MISSING',n); continue
            eal.rename_asset(k,G+'/Meshes/'+n)
    M={}
    for n,d in info.items():
        s=unreal.load_asset(G+'/Meshes/'+n); M[n]=s; b=s.get_bounding_box(); ex=(d['min'][0]*100,-d['max'][1]*100,d['min'][2]*100)
        if max(abs(b.min.x-ex[0]),abs(b.min.y-ex[1]),abs(b.min.z-ex[2]))>3: L('AXIS?',n,b.min,ex)
        for i,q in enumerate(s.get_editor_property('static_materials')):
            k=str(q.get_editor_property('material_slot_name')); k=k if k in('M_ConcreteA','M_ConcreteB','M_Ground','M_Steel','M_Ivy','M_Grass') else d['mats'][min(i,len(d['mats'])-1)]
            if n=='SM_SinkCurb' and 'Concrete' in k: k='M_Ground'
            s.set_material(i,unreal.load_asset(G+'/Materials/'+k))
        ns=s.get_editor_property('nanite_settings'); ns.set_editor_property('enabled',True); sub.set_nanite_settings(s,ns,True); sub.remove_collisions(s)
        if d['boxes']: unreal.MazeInstances.set_mesh_boxes(s,[unreal.Box(unreal.Vector(a[0]*100,-b_[1]*100,a[2]*100),unreal.Vector(b_[0]*100,-a[1]*100,b_[2]*100)) for a,b_ in d['boxes']])
    for n in old:
        if n not in M and eal.does_asset_exist(G+'/Meshes/'+n): M[n]=unreal.load_asset(G+'/Meshes/'+n)
    eal.save_directory(G+'/Meshes',False,True); real=lambda n: n.replace('SM_ShiftWall','SM_RiseWall').replace('SM_Boulder','SM_Crag')
    if eal.does_directory_exist(G+'/ImportTmp'): eal.delete_directory(G+'/ImportTmp')
    les.load_level(mp); gone={}; keep=[]
    KILL=('MazeInstances','MazeMover','MazeFloor','MazeExit','MazePlates')
    for a in eas.get_all_level_actors():
        c=a.get_class().get_name()
        if c in KILL: gone[c]=gone.get(c,0)+1; eas.destroy_actor(a)
        else: keep.append(a.get_actor_label()+':'+c)
    L('removed',gone,'kept',keep)
    V=lambda x,y,z: unreal.Vector(x*100,-y*100,z*100); Y=lambda d: unreal.Rotator(roll=0,pitch=0,yaw=d)
    def sp(c,loc=unreal.Vector(0,0,0),rot=unreal.Rotator(0,0,0),lab=None,fold=None):
        a=eas.spawn_actor_from_class(c,loc,rot)
        if lab: a.set_actor_label(lab)
        if fold: a.set_folder_path(fold)
        return a
    SOLID=('SM_Wall','SM_Pillar','SM_DoorFrame'); cull={'SM_GrassStrip':8000,'SM_Rubble':6000,'SM_GrassPatch':11000,'SM_VineRope':26000,'SM_ShiftRail':9000,'SM_SwingRail':9000,'SM_SinkCurb':9000}
    for n,l in scene['statics'].items():
        a=sp(unreal.MazeInstances,lab=n.replace('SM_','Set_'),fold='Maze/Static'); k=next((v for q,v in cull.items() if n.startswith(q)),0)
        tr=[unreal.Transform(V(*t[:3]),Y(-t[3]),unreal.Vector(t[4],t[5],.3 if n=='SM_Ground' else t[6])) for t in l]
        hit=n.startswith(SOLID) or n in BLD or bool(info.get(n,{}).get('boxes'))
        small=n.startswith(('SM_GrassPatch','SM_GrassStrip','SM_Rubble','SM_ShiftRail','SM_SwingRail','SM_SinkCurb','SM_VineRope'))
        a.setup(M[real(n)],tr,hit,not n.startswith(('SM_GrassPatch','SM_Rubble','SM_ShiftRail','SM_SwingRail','SM_SinkCurb')),k,not small)
    pl=unreal.load_asset('/Engine/BasicShapes/Plane'); a=sp(unreal.MazeInstances,lab='Set_Underlay',fold='Maze/Static'); a.setup(pl,[unreal.Transform(unreal.Vector(0,0,-9),Y(0),unreal.Vector(9000,9000,1))],False,False,0,False); a.get_component_by_class(unreal.InstancedStaticMeshComponent).set_material(0,unreal.load_asset(G+'/Materials/M_Ground'))
    K=unreal.MazeMoverKind; si=0; di=0; paint=[unreal.load_asset(G+'/Materials/MI_TitlePaint_%d'%i) for i in(0,1)]
    for m in scene['movers']:
        a=sp(unreal.MazeMover,V(*m['a'][:3]),Y(-m['a'][3]),m['name'],'Maze/Moving/'+m['kind']); a.get_editor_property('body').set_static_mesh(M[real(m['mesh'])]); sc=m.get('scale',1)
        if m.get('steel'): a.get_editor_property('steel').set_static_mesh(M[m['steel']])
        a.set_actor_scale3d(unreal.Vector(sc*m.get('sx',1),sc,sc))
        for k,v in(('kind',{'door':K.DOOR,'slide':K.SLIDE,'sink':K.SINK,'swing':K.SWING}[m['kind']]),('loc_a',V(*m['a'][:3])),('loc_b',V(*m['b'][:3])),('yaw_a',-m['a'][3]),('yaw_b',-m['b'][3]),('ambient',bool(m['amb']))): a.set_editor_property(k,v)
        if m.get('pivot'): a.set_editor_property('pivot',V(m['pivot'][0],m['pivot'][1],0)); a.set_editor_property('reach',m['reach']*100)
        if m['kind']=='door': a.set_editor_property('lead',m['name'].endswith('LeafL'))
        if m['name'].startswith('Door_South_Leaf'):
            left=m['a'][0]>0; p=a.get_editor_property('paint'); p.set_decal_material(paint[0 if left else 1]); p.set_editor_property('decal_size',unreal.Vector(27,185,324)); p.set_editor_property('relative_location',unreal.Vector(-15 if left else 15,-113,790)); p.set_editor_property('relative_rotation',unreal.Rotator(roll=0,pitch=0,yaw=90)); p.set_visibility(True)
        if m['kind']=='door': a.set_editor_property('duration',8.0); a.set_editor_property('delay',min(di//2,8)*.35); di+=1
        else: a.set_editor_property('duration',{'slide':7.5,'sink':9.0,'swing':7.0}[m['kind']]*(1.2 if sc>1 else 1)); a.set_editor_property('delay',(si*37%23)*.26); si+=1
    sp(unreal.MazeFloor,unreal.Vector(0,0,-100),lab='Floor',fold='Maze'); sp(unreal.MazePlates,lab='Plates',fold='Maze')
    wv=lambda p:[V(c[0],c[1],0) for c in p]; spots=[unreal.Vector(230,250,95)]; runs=[]
    for p in(scene['routeA'],scene['routeB']):
        p=[q for q in p if math.hypot(*q[:2])<700]; i=2
        while i<len(p)-1:
            j=i+1; d=math.atan2(p[j][1]-p[i][1],p[j][0]-p[i][0])
            while j+1<len(p) and abs((math.atan2(p[j+1][1]-p[j][1],p[j+1][0]-p[j][0])-d+math.pi)%(2*math.pi)-math.pi)<.05: j+=1
            runs.append((math.dist(p[i][:2],p[j][:2]),p[i],d)); i=j
    runs.sort(key=lambda q:-q[0]); L('longest runs',[round(r[0]) for r in runs[:6]]); spots+=[unreal.Vector(c[0]*100,-c[1]*100,math.degrees(-d)) for _,c,d in runs[:5]]
    for i,z in enumerate(scene['zones']):
        x=sp(unreal.MazeExit,V(z[0],z[1],2.5),Y(-z[2]),'EscapeZone_%d'%i,'Maze')
        if i==0:
            x.set_editor_property('route',wv(scene['routeA'])); x.set_editor_property('route_b',wv(scene['routeB'])); x.set_editor_property('spots',spots)
            x.set_editor_property('nodes',[unreal.Vector2D(q[0]*100,-q[1]*100) for q in scene['nodes']]); x.set_editor_property('links',[int(v) for l in scene['links'] for v in l])
    les.save_current_level(); eal.save_directory(G+'/Maps',False,True); L('LEVEL SAVED actors',len(eas.get_all_level_actors()))
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
