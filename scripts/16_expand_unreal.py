"""TRIALS, big version: puts the giant maze into Maze.umap. Run by "Expand Maze.bat". Sky, lights, sounds and players are left alone."""
import unreal,json,os,math,traceback
B='C:/Users/Sam/Documents/ConcreteMaze'; O=B+'/export/ue'; G='/Game/Maze'; TMP=G+'/ImportTmp'
L=lambda *a: unreal.log('EXPAND '+' '.join(str(x) for x in a))
eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools()
MOSS="""float3 q=P/240.0; float s=0.0, a=0.5;
for(int o=0;o<4;o++){ float3 i=floor(q), f=frac(q); f=f*f*(3.0-2.0*f); float n=0.0;
 for(int k=0;k<8;k++){ float3 c=float3(k&1,(k>>1)&1,(k>>2)&1); float h=frac(sin(dot(i+c,float3(127.1,311.7,74.7)))*43758.5453); float3 w=lerp(1.0-f,f,c); n+=h*w.x*w.y*w.z; }
 s+=a*n; a*=0.5; q=q*2.03+17.0; }
s+=0.16*exp(-max(P.z,0.0)/380.0)+(D-0.5)*0.14; return smoothstep(0.45,0.57,s);"""
def imp(files,dst):
    ts=[]
    for f in files:
        t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False
        try: t.set_editor_property('async_',False)
        except Exception: pass
        ts.append(t)
    tools.import_asset_tasks(ts)
def bring(names,folder):
    """glb files in, each under its own name"""
    if eal.does_directory_exist(TMP): eal.delete_directory(TMP)
    imp([O+'/giant/'+n+'.glb' for n in names],TMP); found={}
    for p in eal.list_assets(TMP,True):
        a=unreal.load_asset(p.split('.')[0])
        if isinstance(a,unreal.StaticMesh): found[a.get_name()]=p.split('.')[0]
    out={}
    for n in names:
        k=found.get(n) or next((v for q,v in found.items() if n in q),None)
        if not k: raise RuntimeError('mesh did not import: '+n)
        dst=folder+'/'+n
        if eal.does_asset_exist(dst): eal.delete_asset(dst)
        if not eal.rename_asset(k,dst): raise RuntimeError('could not name '+n)
        out[n]=unreal.load_asset(dst)
    return out
def main():
    info=json.load(open(O+'/giant/meshes_giant.json')); works=json.load(open(O+'/giant/meshes_works.json')); info.update(works); scene=json.load(open(O+'/scene_full.json')); Z=scene['maze']; P=Z['pitch']*100; C0=Z['C']
    tex={n:unreal.load_asset(G+'/Textures/'+n) for n in('T_ConcreteA_BC','T_ConcreteA_R','T_ConcreteA_N','T_ConcreteB_BC','T_ConcreteB_R','T_ConcreteB_N','T_Ground_R','T_Detail_M','T_Detail_N')}
    # ---- materials
    def newmat(n):
        p=G+'/Materials/'+n
        if eal.does_asset_exist(p): m=unreal.load_asset(p); mel.delete_all_material_expressions(m)
        else: m=tools.create_asset(n,G+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
        for u in('used_with_nanite','used_with_instanced_static_meshes'):
            try: m.set_editor_property(u,True)
            except Exception as e: L('usage',u,e)
        return m
    E=lambda m,c,x,y: mel.create_material_expression(m,c,x,y)
    MP=unreal.MaterialProperty; mats={}
    def cust(m,code,inp,out,x,y):
        c=E(m,unreal.MaterialExpressionCustom,x,y); c.set_editor_property('code',code); c.set_editor_property('output_type',out)
        a=[]
        for i in inp: q=unreal.CustomInput(); q.set_editor_property('input_name',i); a.append(q)
        c.set_editor_property('inputs',a); return c
    ST=unreal.MaterialSamplerType
    def samp(m,t,st,x,y):
        s=E(m,unreal.MaterialExpressionTextureSample,x,y); s.set_editor_property('texture',tex[t]); s.set_editor_property('sampler_type',st); return s
    # ---- where heavy things are moving right now, written by the game every frame
    pc=G+'/Materials/MPC_Shake'; mpc=unreal.load_asset(pc) if eal.does_asset_exist(pc) else tools.create_asset('MPC_Shake',G+'/Materials',unreal.MaterialParameterCollection,unreal.MaterialParameterCollectionFactoryNew())
    if len(mpc.get_editor_property('vector_parameters'))<3:
        vs=[]
        for k in range(3): v=unreal.CollectionVectorParameter(); v.set_editor_property('parameter_name','Shake%d'%k); v.set_editor_property('default_value',unreal.LinearColor(0,0,0,0)); vs.append(v)
        mpc.set_editor_property('vector_parameters',vs)
    F1,F2,F3=unreal.CustomMaterialOutputType.CMOT_FLOAT1,unreal.CustomMaterialOutputType.CMOT_FLOAT2,unreal.CustomMaterialOutputType.CMOT_FLOAT3
    link=mel.connect_material_expressions
    def pbr(n,T,metal=False,size=24.0,wet=False,moving=False,tint=None,mossy=.92):
        m=newmat(n); wp=E(m,unreal.MaterialExpressionWorldPosition,-2300,-600); tm=E(m,unreal.MaterialExpressionTime,-2300,-450); tc=E(m,unreal.MaterialExpressionTextureCoordinate,-2300,-250)
        am=cust(m,'float a=0; a+=S0.w*pow(saturate(1-length(P.xy-S0.xy)/3000.0),2); a+=S1.w*pow(saturate(1-length(P.xy-S1.xy)/3000.0),2); a+=S2.w*pow(saturate(1-length(P.xy-S2.xy)/3000.0),2); return min(a,1.6);',['P','S0','S1','S2'],F1,-2000,-600); link(wp,'',am,'P')
        sh=[]
        for k in range(3): c=E(m,unreal.MaterialExpressionCollectionParameter,-2300,-60+90*k); c.set_editor_property('collection',mpc); c.set_editor_property('parameter_name','Shake%d'%k); sh.append(c); link(c,'',am,'S%d'%k)
        # the surface itself buzzes a few millimetres
        uv=cust(m,'float q=P.x*0.011+P.y*0.013+P.z*0.017; return UV+float2(sin(T*173.0+q),sin(T*211.0+q*1.7))*A*%.7f;'%(.0085/size),['UV','P','T','A'],F2,-1700,-300)
        link(tc,'',uv,'UV'); link(wp,'',uv,'P'); link(tm,'',uv,'T'); link(am,'',uv,'A')
        bc=samp(m,T+'_BC',ST.SAMPLERTYPE_COLOR,-1300,-300); r=samp(m,T+'_R',ST.SAMPLERTYPE_MASKS,-1300,0); nn=samp(m,T+'_N',ST.SAMPLERTYPE_NORMAL,-1300,300)
        for q in(bc,r,nn): link(uv,'',q,'UVs')
        mu=cust(m,'return float2(P.x+P.y*0.73,P.z*1.3+P.y*0.31+P.x*0.17)/7300.0;',['P'],F2,-1700,-800); link(wp,'',mu,'P'); mc=samp(m,'T_Ground_R',ST.SAMPLERTYPE_MASKS,-1300,-700); link(mu,'',mc,'UVs')
        if metal:
            cb=cust(m,'return C*lerp(0.80,1.06,saturate(M));',['C','M'],F3,-600,-350); link(bc,'RGB',cb,'C'); link(mc,'R',cb,'M'); q=samp(m,T+'_M',ST.SAMPLERTYPE_MASKS,-1300,600); link(uv,'',q,'UVs')
            mel.connect_material_property(cb,'',MP.MP_BASE_COLOR); mel.connect_material_property(r,'R',MP.MP_ROUGHNESS); mel.connect_material_property(nn,'RGB',MP.MP_NORMAL); mel.connect_material_property(q,'R',MP.MP_METALLIC)
        else:
            # second layer: pores, sand and hairline cracks at about half a millimetre per pixel
            du=cust(m,'return float2(UV.x*0.9994-UV.y*0.0349,UV.x*0.0349+UV.y*0.9994)*%.4f;'%(size/2.4),['UV'],F2,-1500,700); link(uv,'',du,'UV')
            dm=samp(m,'T_Detail_M',ST.SAMPLERTYPE_MASKS,-1300,700); dn=samp(m,'T_Detail_N',ST.SAMPLERTYPE_NORMAL,-1300,950); link(du,'',dm,'UVs'); link(du,'',dn,'UVs')
            cb=cust(m,'float w=smoothstep(0.12,0.4,R); return C*lerp(0.80,1.06,saturate(M))*lerp(1.0,clamp(0.12+D*1.76,0.35,1.5),0.85*w);',['C','M','D','R'],F3,-600,-350); link(bc,'RGB',cb,'C'); link(mc,'R',cb,'M'); link(dm,'R',cb,'D'); link(r,'R',cb,'R')
            ro=cust(m,'float w=smoothstep(0.12,0.4,R); return saturate(R+(D-0.5)*0.55*w);',['R','D'],F1,-600,0); link(r,'R',ro,'R'); link(dm,'G',ro,'D')
            if wet: no=cust(m,'float w=smoothstep(0.12,0.4,R); float3 n=float3(N.xy+D.xy*1.1*w,N.z); float2 d=P.xy-S0.xy; float l=max(length(d),1.0); float2 rip=(d/l)*sin(l*0.21-T*41.0)+0.8*float2(sin(P.x*0.33+T*37.0),sin(P.y*0.37-T*43.0)); n.xy+=rip*(1-w)*saturate(A)*0.20; return normalize(n);',['N','D','R','P','S0','T','A'],F3,-600,350); link(wp,'',no,'P'); link(sh[0],'',no,'S0'); link(tm,'',no,'T'); link(am,'',no,'A')
            else: no=cust(m,'float w=smoothstep(0.12,0.4,R); return normalize(float3(N.xy+D.xy*1.1*w,N.z));',['N','D','R'],F3,-600,350)
            link(nn,'RGB',no,'N'); link(dn,'RGB',no,'D'); link(r,'R',no,'R')
            # moss: soft mats in patches, thicker low down. Moving walls use their own space so it travels with them.
            lp=wp
            if moving:
                lp=E(m,getattr(unreal,'MaterialExpressionLocalPosition',unreal.MaterialExpressionWorldPosition),-2300,1250)
            ms=cust(m,MOSS,['P','D'],F1,-1000,1250); link(lp,'',ms,'P'); link(dm,'R',ms,'D')
            tq='lerp(dot(C,float3(0.3,0.59,0.11)).xxx,C,0.5)*float3(%.3f,%.3f,%.3f)'%tint if tint else 'C'
            c2=cust(m,'return lerp('+tq+',lerp(float3(0.020,0.040,0.008),float3(0.075,0.110,0.024),saturate(D*1.15)),K*%.2f);'%mossy,['C','D','K'],F3,-300,-350); link(cb,'',c2,'C'); link(dm,'R',c2,'D'); link(ms,'',c2,'K')
            r2=cust(m,'return lerp(R,0.96,K);',['R','K'],F1,-300,0); link(ro,'',r2,'R'); link(ms,'',r2,'K')
            n2=cust(m,'return normalize(float3(N.xy+B.xy*1.6*K,N.z));',['N','B','K'],F3,-300,350); link(no,'',n2,'N'); link(dn,'RGB',n2,'B'); link(ms,'',n2,'K'); cb,ro,no=c2,r2,n2
            sp_=E(m,unreal.MaterialExpressionConstant,-600,600); sp_.set_editor_property('r',.35)
            for e,p in((cb,MP.MP_BASE_COLOR),(ro,MP.MP_ROUGHNESS),(no,MP.MP_NORMAL),(sp_,MP.MP_SPECULAR)): mel.connect_material_property(e,'',p)
        mel.recompile_material(m); return m
    for k in 'AB':
        mats['M_Concrete'+k]=pbr('M_Concrete'+k,'T_Concrete'+k,size=36.0); mats['M_ConcreteMove'+k]=pbr('M_ConcreteMove'+k,'T_Concrete'+k,size=36.0,moving=True)
    mats['M_Ground']=unreal.load_asset(G+'/Materials/M_Ground'); mats['M_Ivy']=unreal.load_asset(G+'/Materials/M_Ivy'); 
    for k in('M_Steel','M_Water'): mats[k]=unreal.load_asset(G+'/Materials/'+k)
    # pale stone for the Spans, dark slate for the Shutters: the maze's own concrete, recoloured
    mats['M_SpanA']=pbr('M_SpanA','T_ConcreteA',size=58.0,tint=(1.30,1.16,0.90),mossy=.75); mats['M_SpanB']=pbr('M_SpanB','T_ConcreteB',size=58.0,tint=(1.24,1.10,0.86),mossy=.75)
    mats['M_Slate']=pbr('M_Slate','T_ConcreteB',size=30.0,moving=True,tint=(0.26,0.33,0.36),mossy=.35)
    # the floor: bare poured concrete, one unbroken sheet. Broad cloudy staining and fine grit, no joints or tiles
    m=newmat('M_Floor'); wp=E(m,unreal.MaterialExpressionWorldPosition,-1700,0); NOISE=MOSS[:MOSS.index('s+=0.16')]
    big=cust(m,NOISE.replace('240.0','900.0')+' return smoothstep(0.30,0.64,s);',['P'],F1,-1300,-200); mid=cust(m,NOISE.replace('240.0','110.0')+' return smoothstep(0.28,0.66,s);',['P'],F1,-1300,0)
    ua=cust(m,'return P.xy/260.0;',['P'],F2,-1400,300); ub=cust(m,'return float2(P.x*0.819-P.y*0.574,P.x*0.574+P.y*0.819)/710.0;',['P'],F2,-1400,500)
    for q in(big,mid,ua,ub): link(wp,'',q,'P')
    d1=samp(m,'T_Detail_M',ST.SAMPLERTYPE_MASKS,-1100,300); d2=samp(m,'T_Detail_M',ST.SAMPLERTYPE_MASKS,-1100,520); n1=samp(m,'T_Detail_N',ST.SAMPLERTYPE_NORMAL,-1100,740)
    link(ua,'',d1,'UVs'); link(ub,'',d2,'UVs'); link(ua,'',n1,'UVs')
    c=cust(m,'float g=clamp(0.35+D*0.80+(E-0.5)*0.45,0.45,1.35); return lerp(float3(0.115,0.110,0.100),float3(0.225,0.218,0.202),A*0.65+B*0.35)*g;',['A','B','D','E'],F3,-600,0); r=cust(m,'return saturate(0.80+(1-A)*0.06+(D-0.5)*0.20);',['A','D'],F1,-600,250); n=cust(m,'return normalize(float3(N.xy*0.9,N.z));',['N'],F3,-600,450)
    link(big,'',c,'A'); link(mid,'',c,'B'); link(d1,'R',c,'D'); link(d2,'R',c,'E'); link(big,'',r,'A'); link(d1,'G',r,'D'); link(n1,'RGB',n,'N')
    for e,p in((c,MP.MP_BASE_COLOR),(r,MP.MP_ROUGHNESS),(n,MP.MP_NORMAL)): mel.connect_material_property(e,'',p)
    mel.recompile_material(m); mats['M_Floor']=m
    # the overgrowth kit's one material: solid leaves, light through them, a little wind where the kit says they are loose
    eal.make_directory(G+'/Overgrowth'); imp([O+'/giant/T_Overgrowth_%s.png'%k for k in('BaseColor','Normal_DX')],G+'/Overgrowth'); tb,tn=[unreal.load_asset(G+'/Overgrowth/T_Overgrowth_'+k) for k in('BaseColor','Normal_DX')]
    if not tb or not tn: raise RuntimeError('overgrowth textures did not import')
    tn.set_editor_property('srgb',False); tn.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP); tex['og_b'],tex['og_n']=tb,tn
    m=newmat('M_Overgrowth'); m.set_editor_property('two_sided',True); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    b=samp(m,'og_b',ST.SAMPLERTYPE_COLOR,-900,0); n=samp(m,'og_n',ST.SAMPLERTYPE_NORMAL,-900,300); c=cust(m,'return C*float3(0.80,0.76,0.80);',['C'],F3,-500,0); link(b,'RGB',c,'C'); sc_=cust(m,'return C*C*float3(0.9,1.0,0.5);',['C'],F3,-500,150); link(b,'RGB',sc_,'C'); r=E(m,unreal.MaterialExpressionConstant,-500,300); r.set_editor_property('r',.85)
    v=E(m,unreal.MaterialExpressionVertexColor,-900,600); w=E(m,unreal.MaterialExpressionWorldPosition,-900,750); w.set_editor_property('world_position_shader_offset',unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS); t=E(m,unreal.MaterialExpressionTime,-900,900)
    o=cust(m,'float a=sin(T*1.3+P.x*0.02+P.z*0.013+V.y*6.28)+0.4*sin(T*3.3+P.y*0.06+V.y*17.0); return float3(a*1.1,a*1.1,a*0.35)*saturate(V.x);',['V','P','T'],F3,-500,650); link(v,'',o,'V'); link(w,'',o,'P'); link(t,'',o,'T')
    for e,p in((c,MP.MP_BASE_COLOR),(sc_,MP.MP_SUBSURFACE_COLOR),(r,MP.MP_ROUGHNESS),(o,MP.MP_WORLD_POSITION_OFFSET)): mel.connect_material_property(e,'',p)
    mel.connect_material_property(n,'RGB',MP.MP_NORMAL); mel.recompile_material(m); mats['M_Overgrowth']=m
    L('materials',len(mats))
    # ---- new meshes
    sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem); M=bring(sorted(info),G+'/Meshes')
    def nanite(s,leafy):
        ns=s.get_editor_property('nanite_settings'); ns.set_editor_property('enabled',True)
        if leafy:
            for k,v in(('shape_preservation',getattr(getattr(unreal,'NaniteShapePreservation',None),'PRESERVE_AREA',None)),('preserve_area',True)):
                try: ns.set_editor_property(k,v); break
                except Exception: pass
        sub.set_nanite_settings(s,ns,True)
    for n,d in info.items():
        s=M[n]; b=s.get_bounding_box(); ex=(d['min'][0]*100,-d['max'][1]*100,d['min'][2]*100); err=max(abs(b.min.x-ex[0]),abs(b.min.y-ex[1]),abs(b.min.z-ex[2]))
        if err>3: raise RuntimeError('%s came in the wrong way round or size, off by %.1f cm'%(n,err))
        for i,q in enumerate(s.get_editor_property('static_materials')):
            k=str(q.get_editor_property('material_slot_name')); k=k if k in mats else d['mats'][min(i,len(d['mats'])-1)]
            if k=='M_Ground': k='M_Floor'      # wall tops match the floor
            if 'Shift' in n: k=k.replace('M_Concrete','M_ConcreteMove')
            s.set_material(i,mats[k])
        
        if 'Floor' not in n: nanite(s,'Moss' in n or 'Kit' in n)
        sub.remove_collisions(s)
        if n in works:
            if works[n]['boxes']: unreal.MazeInstances.set_mesh_boxes(s,[unreal.Box(unreal.Vector(a[0]*100,-b[1]*100,a[2]*100),unreal.Vector(b[0]*100,-a[1]*100,b[2]*100)) for a,b in works[n]['boxes']])
        elif 'Moss' not in n: sub.add_simple_collisions(s,unreal.ScriptCollisionShapeType.BOX); s.get_editor_property('body_setup').set_editor_property('collision_trace_flag',unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
    # the little stone yard on the map table
    y0=unreal.load_asset(G+'/TwigHut/SM_MapYard'); ym={str(q.get_editor_property('material_slot_name')):q.get_editor_property('material_interface') for q in y0.get_editor_property('static_materials')}; order=list(ym.values())
    s=bring(['SM_MapYard'],G+'/TwigHut')['SM_MapYard']
    for i,q in enumerate(s.get_editor_property('static_materials')): s.set_material(i,ym.get(str(q.get_editor_property('material_slot_name'))) or order[min(i,len(order)-1)])
    nanite(s,False); sub.remove_collisions(s)
    # meshes the maze already had
    for n in set(scene['statics'])|{m[k] for m in scene['movers'] for k in('mesh','steel') if m[k]}:
        if n not in M:
            M[n]=unreal.load_asset(G+'/Meshes/'+n)
            if not M[n]: raise RuntimeError('missing '+n)
    for n in('SM_DoorLeaf_L','SM_DoorLeaf_R'):
        for i,q in enumerate(M[n].get_editor_property('static_materials')):
            k=q.get_editor_property('material_interface').get_name()
            if k in('M_ConcreteA','M_ConcreteB'): M[n].set_material(i,mats[k.replace('M_Concrete','M_ConcreteMove')])
    if eal.does_directory_exist(TMP): eal.delete_directory(TMP)
    eal.save_directory(G,False,True); L('meshes ready',len(M))
    # ---- level: only the walls, ground, plants and moving parts are replaced
    les=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.load_level(G+'/Maps/Maze'): raise RuntimeError('could not open the level')
    al=eas.get_all_level_actors(); one=lambda c:[a for a in al if isinstance(a,c)][0]; xz,start=one(unreal.MazeExit),one(unreal.PlayerStart); cam=[a for a in al if isinstance(a,unreal.CameraActor) and 'MenuCam' in [str(t) for t in a.get_editor_property('tags')]][0]
    paint={}
    for a in al:
        if isinstance(a,unreal.MazeMover):
            q=a.get_editor_property('paint'); n=a.get_actor_label()
            if n.startswith('Door_South_Leaf'): paint[n]=(q.get_decal_material(),q.get_editor_property('decal_size'),q.get_editor_property('relative_location'),q.get_editor_property('relative_rotation'))
    if len(paint)!=2: raise RuntimeError('title paint not found on the south door')
    for a in al:
        if isinstance(a,(unreal.MazeInstances,unreal.MazeMover)) or a.get_actor_label().startswith('WorksLight'): eas.destroy_actor(a)
    V=lambda x,y,z: unreal.Vector(x*100,-y*100,z*100); Y=lambda d: unreal.Rotator(roll=0,pitch=0,yaw=d)
    def sp(c,loc,rot,lab,fold): a=eas.spawn_actor_from_class(c,loc,rot); a.set_actor_label(lab); a.set_folder_path(fold); return a
    SOLID=tuple(n for n,q in works.items() if q['boxes'])+('SM_GiantWall','SM_GiantPillar','SM_GiantLintel','SM_DoorFrame','SM_Boulder'); cull={'SM_Kit_Ivy':14000,'SM_Kit_Vine':11000,'SM_Kit_Moss_WallBase':7000,'SM_Kit_Moss_Hanging':9000,'SM_Kit_Fern':6000,'SM_Kit':4000,'SM_GrassStrip':8000,'SM_Rubble':6000,'SM_GrassPatch':12000}
    for n,l in scene['statics'].items():
        a=sp(unreal.MazeInstances,unreal.Vector(0,0,0),Y(0),n.replace('SM_','Set_'),'Maze/Static'); tr=[unreal.Transform(V(*t[:3]),Y(-t[3]),unreal.Vector(*t[4:7])) for t in l]
        a.setup(M[n],tr,n.startswith(SOLID),not n.startswith(('SM_Floor','SM_GrassPatch','SM_Rubble','SM_ShiftRail','SM_WorksPool','SM_Kit_Leaves','SM_Kit_Moss','SM_Kit_Grass')),next((v for q,v in cull.items() if n.startswith(q)),0),not n.startswith(('SM_Grass','SM_Rubble','SM_ShiftRail','SM_Kit')))
    K=unreal.MazeMoverKind; si=0
    for i,m in enumerate(scene['movers']):
        a=sp(unreal.MazeMover,V(*m['a'][:3]),Y(-m['a'][3]),m['name'],'Maze/Moving/'+m['kind']); a.get_editor_property('body').set_static_mesh(M[m['mesh']]); a.set_actor_scale3d(unreal.Vector(m['scale'],m['scale'],m['scale']))
        if m['steel']: a.get_editor_property('steel').set_static_mesh(M[m['steel']])
        for k,v in(('kind',{'door':K.DOOR,'slide':K.SLIDE,'sink':K.SINK,'swing':K.SWING}[m['kind']]),('loc_a',V(*m['a'][:3])),('loc_b',V(*m['b'][:3])),('yaw_a',-m['a'][3]),('yaw_b',-m['b'][3]),('ambient',bool(m['amb']))): a.set_editor_property(k,v)
        if m.get('pivot'): a.set_editor_property('pivot',V(m['pivot'][0],m['pivot'][1],0))
        if m['kind']=='door': a.set_editor_property('lead',m['name'].endswith('LeafL')); a.set_editor_property('duration',9.0); a.set_editor_property('delay',(i//2)*.35)
        else: a.set_editor_property('duration',{'slide':10.0,'sink':11.0,'swing':9.0}[m['kind']]); a.set_editor_property('delay',(si*37%23)*.26); si+=1
        if m['name'] in paint: p=a.get_editor_property('paint'); q=paint[m['name']]; p.set_decal_material(q[0]); p.set_editor_property('decal_size',q[1]); p.set_editor_property('relative_location',q[2]); p.set_editor_property('relative_rotation',q[3]); p.set_visibility(True)
    W=scene['works']; xz.set_actor_location(V(W['gate'][0]-4.5,W['gate'][1],2.5),False,False); xz.set_actor_rotation(Y(90),False)
    for i,(x,y,z) in enumerate(W['lamps']):
        c=sp(unreal.PointLight,V(x,y,z),Y(0),'WorksLight_%02d'%i,'Maze/Outside').get_component_by_class(unreal.PointLightComponent); c.set_mobility(unreal.ComponentMobility.MOVABLE)
        for k,v in(('intensity_units',unreal.LightUnits.CANDELAS),('intensity',55.0),('attenuation_radius',2400.0),('light_color',unreal.Color(r=255,g=170,b=92,a=255)),('cast_shadows',False),('volumetric_scattering_intensity',.6),('max_draw_distance',13000.0),('max_distance_fade_range',2500.0)): c.set_editor_property(k,v)
    outA,outB=[[unreal.Vector(x*100,-y*100,0) for x,y in W[k][:-1]] for k in('wayA','wayB')]; wv=lambda p:[unreal.Vector(P*(c[0]-C0),-P*(c[1]-C0),0) for c in p]; xz.set_editor_property('route',wv(Z['pathA'])+outA); xz.set_editor_property('route_b',wv(Z['pathB'])+outB); runs=[]
    for p in(Z['pathA'],Z['pathB']):
        i=3
        while i<len(p)-1:
            j=i+1; d=(p[j][0]-p[i][0],p[j][1]-p[i][1])
            while j+1<len(p) and (p[j+1][0]-p[j][0],p[j+1][1]-p[j][1])==d: j+=1
            runs.append((j-i,p[i],d)); i=j
    runs.sort(key=lambda q:-q[0]); xz.set_editor_property('spots',[unreal.Vector(230,250,95)]+[unreal.Vector(P*(c[0]-C0),-P*(c[1]-C0),math.degrees(math.atan2(-d[1],d[0]))) for _,c,d in runs[:5]])
    # the menu looks at the same door from the same angle; it is bigger and further out now. UE y = 4500 is the south door
    cam.set_actor_location(unreal.Vector(312,4500-1470*1.25,165),False,False)
    if not les.save_current_level(): raise RuntimeError('could not save the level')
    eal.save_directory(G,False,True); L('LEVEL SAVED actors',len(eas.get_all_level_actors()))
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
unreal.SystemLibrary.quit_editor()
