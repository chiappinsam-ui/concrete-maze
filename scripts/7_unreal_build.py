
import unreal,json,os,math,traceback
B='C:/Users/Sam/Documents/ConcreteMaze'; O=B+'/export/ue'; G='/Game/Maze'
L=lambda *a: unreal.log('MAZEBUILD '+' '.join(str(x) for x in a))
eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); reg=unreal.AssetRegistryHelpers.get_asset_registry()
def imp(files,dst):
    ts=[]
    for f in files:
        t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False
        try: t.set_editor_property('async_',False)
        except Exception: pass
        ts.append(t)
    tools.import_asset_tasks(ts); return ts
def main():
    info=json.load(open(O+'/meshes.json')); scene=json.load(open(O+'/scene_big.json'))
    # ---- textures
    tex={}
    tf=[B+'/textures/'+f for f in sorted(os.listdir(B+'/textures')) if f.startswith('T_')]
    nf=[f for f in tf if not eal.does_asset_exist(G+'/Textures/'+os.path.splitext(os.path.basename(f))[0])]
    if nf: imp(nf,G+'/Textures')
    for f in tf:
        n=os.path.splitext(os.path.basename(f))[0]; t=unreal.load_asset(G+'/Textures/'+n); tex[n]=t
        if n.endswith('_N'): t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP); t.set_editor_property('srgb',False); t.set_editor_property('flip_green_channel',True); t.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        elif not n.endswith('_BC'): t.set_editor_property('srgb',False); t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_GRAYSCALE if False else unreal.TextureCompressionSettings.TC_MASKS)
        else: t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_BC7)
    L('textures',len(tex))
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
    def pbr(n,T,metal=False,size=24.0,wet=False):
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
            sp_=E(m,unreal.MaterialExpressionConstant,-600,600); sp_.set_editor_property('r',.35)
            for e,p in((cb,MP.MP_BASE_COLOR),(ro,MP.MP_ROUGHNESS),(no,MP.MP_NORMAL),(sp_,MP.MP_SPECULAR)): mel.connect_material_property(e,'',p)
        mel.recompile_material(m); return m
    mats['M_ConcreteA']=pbr('M_ConcreteA','T_ConcreteA'); mats['M_ConcreteB']=pbr('M_ConcreteB','T_ConcreteB'); mats['M_Ground']=pbr('M_Ground','T_Ground',size=12.0,wet=True); mats['M_Steel']=pbr('M_Steel','T_Steel',True,4.0)
    m=newmat('M_Grit'); k=E(m,unreal.MaterialExpressionConstant3Vector,-300,0); k.set_editor_property('constant',unreal.LinearColor(.21,.20,.18,1)); r=E(m,unreal.MaterialExpressionConstant,-300,200); r.set_editor_property('r',.9); mel.connect_material_property(k,'',MP.MP_BASE_COLOR); mel.connect_material_property(r,'',MP.MP_ROUGHNESS); mel.recompile_material(m)
    def fol(n,wind):
        m=newmat(n); m.set_editor_property('two_sided',True); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        v=E(m,unreal.MaterialExpressionVertexColor,-900,0); c=cust(m,'return V*V*float3(0.80,0.72,0.80);',['V'],unreal.CustomMaterialOutputType.CMOT_FLOAT3,-600,0); mel.connect_material_expressions(v,'',c,'V')
        s=cust(m,'return V*V*float3(0.75,0.80,0.40);',['V'],unreal.CustomMaterialOutputType.CMOT_FLOAT3,-600,150); mel.connect_material_expressions(v,'',s,'V')
        r=E(m,unreal.MaterialExpressionConstant,-600,300); r.set_editor_property('r',.68); sp=E(m,unreal.MaterialExpressionConstant,-600,380); sp.set_editor_property('r',.22)
        w=E(m,unreal.MaterialExpressionWorldPosition,-900,500); w.set_editor_property('world_position_shader_offset',unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS); t=E(m,unreal.MaterialExpressionTime,-900,620)
        o=cust(m,wind,['P','T'],unreal.CustomMaterialOutputType.CMOT_FLOAT3,-600,500); mel.connect_material_expressions(w,'',o,'P'); mel.connect_material_expressions(t,'',o,'T')
        for e,p in((c,MP.MP_BASE_COLOR),(s,MP.MP_SUBSURFACE_COLOR),(r,MP.MP_ROUGHNESS),(sp,MP.MP_SPECULAR),(o,MP.MP_WORLD_POSITION_OFFSET)): mel.connect_material_property(e,'',p)
        mel.recompile_material(m); return m
    mats['M_Grass']=fol('M_Grass','float h=saturate(P.z/45.0); h*=h; float a=sin(T*1.7+P.x*0.012+P.y*0.017)+0.5*sin(T*4.1+P.x*0.05-P.y*0.043); return float3(a*2.6,a*1.5,-abs(a)*0.5)*h;')
    mats['M_Ivy']=fol('M_Ivy','float a=sin(T*1.3+P.x*0.02+P.z*0.013)+0.4*sin(T*3.3+P.y*0.06+P.z*0.05); return float3(a*0.8,a*0.8,a*0.35);')
    m=newmat('M_Water'); c=E(m,unreal.MaterialExpressionConstant3Vector,-400,0); c.set_editor_property('constant',unreal.LinearColor(.008,.011,.009,1)); r=E(m,unreal.MaterialExpressionConstant,-400,200); r.set_editor_property('r',.05); mel.connect_material_property(c,'',MP.MP_BASE_COLOR); mel.connect_material_property(r,'',MP.MP_ROUGHNESS); mel.recompile_material(m); mats['M_Water']=m
    # ---- paint, dust, leaf, sound
    U=B+'/audio/final/'
    if True: imp([U+'T_TitlePaint.png',U+'T_Puff.png'],G+'/Textures')
    for n in('T_TitlePaint','T_Puff'):
        t=unreal.load_asset(G+'/Textures/'+n); t.set_editor_property('srgb',False); t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS); t.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP); t.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP); tex[n]=t
    m=newmat('M_TitlePaint'); m.set_editor_property('material_domain',unreal.MaterialDomain.MD_DEFERRED_DECAL); m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    uv=E(m,unreal.MaterialExpressionTextureCoordinate,-1100,0); of=E(m,unreal.MaterialExpressionScalarParameter,-1100,150); of.set_editor_property('parameter_name','Half')
    c=cust(m,'return float2(UV.y*0.5+H*0.5,1-UV.x);',['UV','H'],unreal.CustomMaterialOutputType.CMOT_FLOAT2,-900,0); mel.connect_material_expressions(uv,'',c,'UV'); mel.connect_material_expressions(of,'',c,'H')
    q=samp(m,'T_TitlePaint',ST.SAMPLERTYPE_MASKS,-650,0); mel.connect_material_expressions(c,'',q,'UVs')
    k=E(m,unreal.MaterialExpressionConstant3Vector,-400,-150); k.set_editor_property('constant',unreal.LinearColor(.62,.105,.018,1)); r=E(m,unreal.MaterialExpressionConstant,-400,150); r.set_editor_property('r',.62)
    op=cust(m,'return saturate(A*0.95);',['A'],unreal.CustomMaterialOutputType.CMOT_FLOAT1,-400,0); mel.connect_material_expressions(q,'R',op,'A')
    for e,p in((k,MP.MP_BASE_COLOR),(r,MP.MP_ROUGHNESS),(op,MP.MP_OPACITY)): mel.connect_material_property(e,'',p)
    mel.recompile_material(m); paint=[]
    for i in(0,1):
        p=G+'/Materials/MI_TitlePaint_%d'%i; mi=unreal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset('MI_TitlePaint_%d'%i,G+'/Materials',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi,m); mel.set_material_instance_scalar_parameter_value(mi,'Half',float(i)); paint.append(mi)
    m=newmat('M_Dust'); m.set_editor_property('translucency_lighting_mode',unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL); m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property('two_sided',True)
    q=samp(m,'T_Puff',ST.SAMPLERTYPE_MASKS,-800,0); pi_=E(m,unreal.MaterialExpressionPerInstanceCustomData,-800,250); a=cust(m,'return saturate(T*I);',['T','I'],unreal.CustomMaterialOutputType.CMOT_FLOAT1,-550,100); mel.connect_material_expressions(q,'R',a,'T'); mel.connect_material_expressions(pi_,'',a,'I')
    df=E(m,unreal.MaterialExpressionDepthFade,-300,100); df.set_editor_property('fade_distance_default',70.0); mel.connect_material_expressions(a,'',df,'Opacity')
    k=E(m,unreal.MaterialExpressionConstant3Vector,-300,-150); k.set_editor_property('constant',unreal.LinearColor(.62,.57,.50,1)); r=E(m,unreal.MaterialExpressionConstant,-300,250); r.set_editor_property('r',1.0)
    em=E(m,unreal.MaterialExpressionConstant3Vector,-300,400); em.set_editor_property('constant',unreal.LinearColor(.060,.055,.049,1))
    for e,p in((k,MP.MP_BASE_COLOR),(df,MP.MP_OPACITY),(r,MP.MP_ROUGHNESS),(em,MP.MP_EMISSIVE_COLOR)): mel.connect_material_property(e,'',p)
    mel.recompile_material(m)
    if not eal.does_asset_exist(G+'/Meshes/SM_Leaf'):
        imp([O+'/SM_Leaf.glb'],G+'/ImportTmp')
        for p in eal.list_assets(G+'/ImportTmp',True):
            if isinstance(unreal.load_asset(p.split('.')[0]),unreal.StaticMesh): eal.rename_asset(p.split('.')[0],G+'/Meshes/SM_Leaf')
    lf=unreal.load_asset(G+'/Meshes/SM_Leaf'); lf.set_material(0,mats['M_Ivy'])
    sd=[f for f in sorted(os.listdir(U)) if f.endswith('.wav')]; imp([U+f for f in sd],G+'/Audio')
    for f in sd:
        w=unreal.load_asset(G+'/Audio/'+f[:-4]); w.set_editor_property('looping','_Loop' in f)
        try: w.set_editor_property('virtualization_mode',unreal.VirtualizationMode.PLAY_WHEN_SILENT if '_Loop' in f else unreal.VirtualizationMode.DISABLED)
        except Exception as e: L('virt',e)
    L('sounds',len(sd)); L('materials',len(mats))
    # ---- meshes
    miss=[n for n in info if not eal.does_asset_exist(G+'/Meshes/'+n)]
    if miss:
        imp([O+'/'+n+'.glb' for n in miss],G+'/ImportTmp')
        found={}
        for p in eal.list_assets(G+'/ImportTmp',True):
            a=unreal.load_asset(p.split('.')[0])
            if isinstance(a,unreal.StaticMesh): found[a.get_name()]=p.split('.')[0]
        L('imported',len(found),list(found.items())[:3])
        for n in miss:
            k=found.get(n) or next((v for q,v in found.items() if n in q or n in v),None)
            if not k: L('MISSING',n); continue
            eal.rename_asset(k,G+'/Meshes/'+n)
    sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem); M={}
    BOX=('SM_Wall','SM_Pillar','SM_Pit','SM_ShiftWall','SM_DoorLeaf','SM_Platform'); CPX=('SM_DoorFrame',); BLD=json.load(open(O+'/boulders.json'))
    for n,d in info.items():
        s=unreal.load_asset(G+'/Meshes/'+n); M[n]=s; b=s.get_bounding_box(); ex=(d['min'][0]*100,-d['max'][1]*100,d['min'][2]*100)
        err=max(abs(b.min.x-ex[0]),abs(b.min.y-ex[1]),abs(b.min.z-ex[2]))
        if err>2: L('AXIS?',n,b.min,ex)
        sl=s.get_editor_property('static_materials')
        for i,q in enumerate(sl):
            k=str(q.get_editor_property('material_slot_name')); mm=mats.get(k) or mats.get(d['mats'][min(i,len(d['mats'])-1)]); 
            if k not in mats: L('slot',n,i,k)
            s.set_material(i,mm)
        ns=s.get_editor_property('nanite_settings'); ns.set_editor_property('enabled',n!='SM_PitWater')
        if n=='SM_Ground':
            try: ns.set_editor_property('fallback_target',unreal.NaniteFallbackTarget.PERCENT_TRIANGLES); ns.set_editor_property('fallback_percent_triangles',1.0)
            except Exception as e: L('fallback',e)
        if 'Grass' in n or 'Ivy' in n:
            for k,v in(('shape_preservation',getattr(getattr(unreal,'NaniteShapePreservation',None),'PRESERVE_AREA',None)),('preserve_area',True)):
                try: ns.set_editor_property(k,v); break
                except Exception: pass
        try: sub.set_nanite_settings(s,ns,True)
        except Exception as e: s.set_editor_property('nanite_settings',ns); L('nanite',e)
        sub.remove_collisions(s); bs=s.get_editor_property('body_setup')
        if n.startswith(BOX) and 'Steel' not in n: sub.add_simple_collisions(s,unreal.ScriptCollisionShapeType.BOX); bs.set_editor_property('collision_trace_flag',unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
        elif n in BLD: unreal.MazeInstances.set_mesh_boxes(s,[unreal.Box(unreal.Vector(a[0]*100,-b[1]*100,0),unreal.Vector(b[0]*100,-a[1]*100,b[2]*100)) for a,b in BLD[n]])
        elif n.startswith(CPX): bs.set_editor_property('collision_trace_flag',unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    L('meshes ready',len(M)); eal.save_directory(G,False,True)
    if eal.does_directory_exist(G+'/ImportTmp'): eal.delete_directory(G+'/ImportTmp')
    # ---- level
    les=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas=unreal.get_editor_subsystem(unreal.EditorActorSubsystem); mp=G+'/Maps/Maze'
    if eal.does_asset_exist(mp):
        les.load_level(mp)
        for a in eas.get_all_level_actors():
            try: eas.destroy_actor(a)
            except Exception: pass
    else: les.new_level(mp)
    V=lambda x,y,z: unreal.Vector(x*100,-y*100,z*100)
    def sp(c,loc=unreal.Vector(0,0,0),rot=unreal.Rotator(0,0,0),lab=None,fold=None):
        a=eas.spawn_actor_from_class(c,loc,rot)
        if lab: a.set_actor_label(lab)
        if fold: a.set_folder_path(fold)
        return a
    Y=lambda d: unreal.Rotator(roll=0,pitch=0,yaw=d)
    cull={'SM_GrassStrip':8000,'SM_Rubble':6000,'SM_GrassPatch':11000,'SM_Ivy':0}
    for n,l in scene['statics'].items():
        a=sp(unreal.MazeInstances,lab=n.replace('SM_','Set_'),fold='Maze/Static'); k=next((v for q,v in cull.items() if n.startswith(q)),0)
        tr=[unreal.Transform(V(*t[:3]),Y(-t[3]),unreal.Vector(1,1,.3 if n=='SM_Ground' else 1)) for t in l]
        a.setup(M[n],tr,(n.startswith(BOX+CPX) or n in BLD) and 'Water' not in n,not n.startswith(('SM_GrassPatch','SM_Rubble','SM_PitWater','SM_ShiftRail')),k,not n.startswith(('SM_Grass','SM_Rubble','SM_ShiftRail')))
    K=unreal.MazeMoverKind; si=0
    for i,m in enumerate(scene['movers']):
        a=sp(unreal.MazeMover,V(*m['a'][:3]),Y(-m['a'][3]),m['name'],'Maze/Moving/'+m['kind']); a.get_editor_property('body').set_static_mesh(M[m['mesh']])
        if m['steel']: a.get_editor_property('steel').set_static_mesh(M[m['steel']])
        a.set_editor_property('kind',{'door':K.DOOR,'slide':K.SLIDE,'sink':K.SINK,'swing':K.SWING}[m['kind']]); a.set_editor_property('loc_a',V(*m['a'][:3])); a.set_editor_property('loc_b',V(*m['b'][:3])); a.set_editor_property('yaw_a',-m['a'][3]); a.set_editor_property('yaw_b',-m['b'][3]); a.set_editor_property('ambient',bool(m['amb']))
        if m.get('pivot'): a.set_editor_property('pivot',V(m['pivot'][0],m['pivot'][1],0))
        if m['kind']=='door': a.set_editor_property('lead',m['name'].endswith('LeafL'))
        if m['name'].startswith('Door_South_Leaf'):
            left=m['a'][0]>0; p=a.get_editor_property('paint'); p.set_decal_material(paint[0 if left else 1]); p.set_editor_property('decal_size',unreal.Vector(27,185,324)); p.set_editor_property('relative_location',unreal.Vector(-15 if left else 15,-113,790)); p.set_editor_property('relative_rotation',unreal.Rotator(roll=0,pitch=0,yaw=90)); p.set_visibility(True)
        if m['kind']=='door': a.set_editor_property('duration',8.0); a.set_editor_property('delay',(i//2)*.35)
        else: a.set_editor_property('duration',{'slide':7.5,'sink':9.0,'swing':7.0}[m['kind']]); a.set_editor_property('delay',(si*37%23)*.26); si+=1
    sp(unreal.MazeFloor,unreal.Vector(0,0,-100),lab='Floor',fold='Maze')
    sp(unreal.PlayerStart,unreal.Vector(230,250,95),unreal.Rotator(roll=0,pitch=7,yaw=95),'PlayerStart')
    ex=scene['maze']['exit']; xz=sp(unreal.MazeExit,V(12*(ex[0]-scene['maze']['C']),12*(ex[1]-scene['maze']['C'])+6+5.5,2.5),lab='EscapeZone')
    C0=scene['maze']['C']; wv=lambda p:[unreal.Vector(1200*(c[0]-C0),-1200*(c[1]-C0),0) for c in p]
    xz.set_editor_property('route',wv(scene['maze']['pathA'])); xz.set_editor_property('route_b',wv(scene['maze']['pathB']))
    runs=[]
    for p in(scene['maze']['pathA'],scene['maze']['pathB']):
        a_=2
        while a_<len(p)-1:
            b_=a_+1; d_=(p[b_][0]-p[a_][0],p[b_][1]-p[a_][1])
            while b_+1<len(p) and (p[b_+1][0]-p[b_][0],p[b_+1][1]-p[b_][1])==d_: b_+=1
            runs.append((b_-a_,p[a_],d_)); a_=b_
    runs.sort(key=lambda q:-q[0]); L('longest runs',runs[:6])
    xz.set_editor_property('spots',[unreal.Vector(230,250,95)]+[unreal.Vector(1200*(c[0]-C0),-1200*(c[1]-C0),math.degrees(math.atan2(-d[1],d[0]))) for _,c,d in runs[:5]])
    d=unreal.Vector(235-250,1685-330,625-165); cam=sp(unreal.CameraActor,unreal.Vector(250,330,165),unreal.MathLibrary.make_rot_from_x(d),'MenuCam'); cam.set_editor_property('tags',['MenuCam']); cam.camera_component.set_editor_property('field_of_view',82.0); cam.camera_component.set_editor_property('constrain_aspect_ratio',False)
    # ---- light
    s=sp(unreal.DirectionalLight,unreal.Vector(0,0,6000),unreal.MathLibrary.make_rot_from_x(unreal.Vector(.238,.691,-.682)),'Sun','Lighting'); c=s.get_component_by_class(unreal.DirectionalLightComponent); c.set_mobility(unreal.ComponentMobility.MOVABLE)
    for k,v in(('intensity',7.5),('use_temperature',True),('temperature',6100.0),('atmosphere_sun_light',True),('light_source_angle',.6),('volumetric_scattering_intensity',1.3),('indirect_lighting_intensity',1.15)): c.set_editor_property(k,v)
    sp(unreal.SkyAtmosphere,lab='SkyAtmosphere',fold='Lighting')
    k=sp(unreal.SkyLight,unreal.Vector(0,0,5000),lab='SkyLight',fold='Lighting').get_component_by_class(unreal.SkyLightComponent); k.set_mobility(unreal.ComponentMobility.MOVABLE); k.set_editor_property('real_time_capture',True); k.set_editor_property('intensity',3.3)
    f=sp(unreal.ExponentialHeightFog,unreal.Vector(0,0,0),lab='Fog',fold='Lighting').get_component_by_class(unreal.ExponentialHeightFogComponent)
    for a_,v in(('fog_density',.018),('fog_height_falloff',.12),('volumetric_fog',True),('volumetric_fog_scattering_distribution',.45),('volumetric_fog_extinction_scale',1.6),('volumetric_fog_distance',9000.0)):
        try: f.set_editor_property(a_,v)
        except Exception as e:
            try: f.set_editor_property('enable_volumetric_fog',v)
            except Exception: L('fog',a_,e)
    sp(unreal.VolumetricCloud,lab='Clouds',fold='Lighting')
    p=sp(unreal.PostProcessVolume,lab='Look',fold='Lighting'); p.set_editor_property('unbound',True); q=p.get_editor_property('settings')
    for a_,v in(('auto_exposure_method',unreal.AutoExposureMethod.AEM_HISTOGRAM),('auto_exposure_min_brightness',-3.2),('auto_exposure_max_brightness',2.4),('auto_exposure_bias',-.15),('local_exposure_highlight_contrast_scale',.72),('local_exposure_shadow_contrast_scale',.58),('auto_exposure_speed_up',2.0),('auto_exposure_speed_down',1.2),('bloom_intensity',.35),('vignette_intensity',.25),('film_grain_intensity',.12),('motion_blur_amount',.10),('scene_fringe_intensity',.12),('color_saturation',unreal.Vector4(.93,.93,.93,1)),('lumen_scene_detail',1.5),('lumen_final_gather_quality',1.1)):
        try: q.set_editor_property('override_'+a_,True); q.set_editor_property(a_,v)
        except Exception as e: L('pp',a_,e)
    p.set_editor_property('settings',q)
    les.save_current_level(); eal.save_directory(G,False,True); L('LEVEL SAVED actors',len(eas.get_all_level_actors()))
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
