import unreal,json,os,math,traceback,shutil,glob
LEVEL_ONLY=os.path.exists('C:/Users/Sam/Documents/ConcreteMaze/scripts/level_only.flag')
B='C:/Users/Sam/Documents/ConcreteMaze'; O=B+'/export/ue'; G='/Game/Maze'
L=lambda *a: unreal.log('BIGBUILD '+' '.join(str(x) for x in a))
eal=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools()
def materials():
    """ground, rock, bark and leaves for the starting field"""
    mel=unreal.MaterialEditingLibrary; MP=unreal.MaterialProperty; ST=unreal.MaterialSamplerType; F1,F2,F3=unreal.CustomMaterialOutputType.CMOT_FLOAT1,unreal.CustomMaterialOutputType.CMOT_FLOAT2,unreal.CustomMaterialOutputType.CMOT_FLOAT3
    tf=sorted(glob.glob(B+'/textures/glade/T_*.jpg')); nf=[f for f in tf if not eal.does_asset_exist(G+'/Textures/'+os.path.basename(f)[:-4])]
    if nf:
        ts=[]
        for f in nf: t=unreal.AssetImportTask(); t.filename=f; t.destination_path=G+'/Textures'; t.automated=True; t.replace_existing=True; t.save=False; ts.append(t)
        tools.import_asset_tasks(ts)
        for f in nf:
            n=os.path.basename(f)[:-4]; t=unreal.load_asset(G+'/Textures/'+n)
            if n.endswith('_N'): t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP); t.set_editor_property('srgb',False); t.set_editor_property('flip_green_channel',True); t.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
            elif n.endswith('_R'): t.set_editor_property('srgb',False); t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS)
            else: t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_BC7)
        eal.save_directory(G+'/Textures',True,True); L('textures',len(nf))
    VER='11'; vf=B+'/scripts/glade_mat.ver'
    if os.path.exists(vf) and open(vf).read()==VER and eal.does_asset_exist(G+'/Materials/M_Field'): return
    def new(n,folder='/Materials/'):
        p=G+folder+n
        if eal.does_asset_exist(p): m=unreal.load_asset(p); mel.delete_all_material_expressions(m)
        else: m=tools.create_asset(n,G+folder[:-1],unreal.Material,unreal.MaterialFactoryNew())
        for u in('used_with_nanite','used_with_instanced_static_meshes'): m.set_editor_property(u,True)
        return m
    E=mel.create_material_expression; lk=mel.connect_material_expressions
    def cu(m,code,inp,out,x,y):
        c=E(m,unreal.MaterialExpressionCustom,x,y); c.set_editor_property('code',code); c.set_editor_property('output_type',out); a=[]
        for i in inp: q=unreal.CustomInput(); q.set_editor_property('input_name',i); a.append(q)
        c.set_editor_property('inputs',a)
        for i,v in inp.items(): lk(v[0],v[1],c,i)
        return c
    def tx(m,t,uv,y,x=-900):
        s=E(m,unreal.MaterialExpressionTextureSample,x,y); s.set_editor_property('texture',unreal.load_asset(G+'/Textures/'+t)); s.set_editor_property('sampler_type',ST.SAMPLERTYPE_NORMAL if t.endswith('_N') else ST.SAMPLERTYPE_MASKS if t[-2:] in('_R','_M') else ST.SAMPLERTYPE_COLOR); s.set_editor_property('sampler_source',unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS); lk(uv,'',s,'UVs'); return s
    def done(m,**k):
        for n,v in k.items(): mel.connect_material_property(v,'',getattr(MP,'MP_'+n.upper()))
        mel.recompile_material(m)
    # the ground: grass, two sizes of it so it never repeats, leaves and soil under the trees
    m=new('M_Field'); wp=E(m,unreal.MaterialExpressionWorldPosition,-2000,0); P={'P':(wp,'')}
    u1=cu(m,'return P.xy/520.0;',P,F2,-1300,0); u2=cu(m,'return float2(P.x*0.82-P.y*0.57,P.x*0.57+P.y*0.82)/1410.0;',P,F2,-1300,150); u3=cu(m,'return float2(P.x*0.94+P.y*0.34,P.y*0.94-P.x*0.34)/430.0;',P,F2,-1300,300); u4=cu(m,'return float2(P.x+P.y*0.21,P.y-P.x*0.17)/9300.0;',P,F2,-1300,450)
    a=[tx(m,'T_Field_'+k,u1,-600+i*200) for i,k in enumerate(('BC','N','R'))]; b=[tx(m,'T_Field_'+k,u2,0+i*200) for i,k in enumerate(('BC','N'))]; l=[tx(m,'T_Litter_'+k,u3,400+i*200) for i,k in enumerate(('BC','N','R'))]; mc=tx(m,'T_Ground_R',u4,1000); mb=tx(m,'T_Ground_R',u2,1200)
    wd=cu(m,"""float2 q=float2(P.x,-P.y)/100.0; float e=118.0-0.00019*q.x*q.x; float2 A=float2(q.x/80.0,1.3),B=float2(q.x/31.0,4.2); float g=.5;
for(int o=0;o<4;o++){ e+=18*g*(sin(A.x*.9+o*3.1)*cos(A.y*1.1+o*1.3)+sin((A.x+A.y)*.63+o*2.2)*.6); e+=8*g*(sin(B.x*.9+o*3.1)*cos(B.y*1.1+o*1.3)+sin((B.x+B.y)*.63+o*2.2)*.6); A*=float2(2.03,1.97); B*=float2(2.03,1.97); g*=.5; }
float p=7*sin(q.y/29.0)+4*sin(q.y/13.0+1); p*=1-saturate((q.y-222)/30); float t=smoothstep(2.6,1.0,abs(q.x-p)+(M-.5)*2.5)*smoothstep(100,125,q.y);
float h=smoothstep(8.5,5.0,length(q-float2(36,180))+(M-.5)*4); float w=smoothstep(-6,10,q.y-e+(M-.5)*26); float b=saturate(E*1.5+(M-.5)*1.1*step(.03,E)); return saturate(max(max(w,b),max(t,h)));""",{'P':(wp,''),'M':(mb,'R'),'E':(E(m,unreal.MaterialExpressionVertexColor,-900,1400),'R')},F1,-400,900)
    k=cu(m,'float k=saturate((M-.35)*2.2); float3 f=lerp(A,B,k*.6); f*=lerp(float3(.80,.84,.78),float3(1.16,1.06,1.05),saturate(C*1.25-.1)); float d=saturate((length(P-Cm)-2500)/20000.0); f*=lerp(float3(.86,.90,.86),float3(.50,.60,.50),d); return lerp(f,L*lerp(.42,.72,M)*lerp(1,.72,d),W);',{'P':(wp,''),'Cm':(E(m,unreal.MaterialExpressionCameraPositionWS,-2000,300),''),'A':(a[0],'RGB'),'B':(b[0],'RGB'),'L':(l[0],'RGB'),'M':(mb,'R'),'C':(mc,'R'),'W':(wd,'')},F3,-100,0)
    n=cu(m,'float3 f=normalize(float3(A.xy+B.xy*.7,A.z)); return normalize(lerp(f,L,W));',{'A':(a[1],'RGB'),'B':(b[1],'RGB'),'L':(l[1],'RGB'),'W':(wd,'')},F3,-100,300); r=cu(m,'return lerp(A,L,W);',{'A':(a[2],'R'),'L':(l[2],'R'),'W':(wd,'')},F1,-100,500); sp_=E(m,unreal.MaterialExpressionConstant,-100,700); sp_.set_editor_property('r',.22); done(m,base_color=k,normal=n,roughness=r,specular=sp_)
    # rock and bark, moss where it would grow
    for nm,T,code in(('M_Rock','Rock','float g=smoothstep(.62,.93,N.z+(M-.5)*.55); return lerp(C*lerp(.78,1.12,M),float3(.052,.060,.018)*(.6+.9*R),g*.72);'),('M_BarkOak','BarkOak','float g=smoothstep(.5,.95,saturate(1-P.z/260.0)*.75+N.z*.7+(M-.5)*.8); return lerp(C*lerp(.8,1.15,M),float3(.050,.064,.016)*(.55+.9*R),g*.65);'),('M_BarkPine','BarkPine','float g=smoothstep(.6,1.0,saturate(1-P.z/180.0)*.7+N.z*.6+(M-.5)*.8); return lerp(C*lerp(.8,1.15,M),float3(.050,.060,.018)*(.55+.9*R),g*.5);')):
        m=new(nm); wp=E(m,unreal.MaterialExpressionWorldPosition,-2000,0); tc=E(m,unreal.MaterialExpressionTextureCoordinate,-1500,0); vn=E(m,unreal.MaterialExpressionVertexNormalWS,-1500,300); mu=cu(m,'return float2(P.x+P.z*.4,P.y+P.z*.55)/610.0;',{'P':(wp,'')},F2,-1300,500); c,n,r=[tx(m,'T_%s_%s'%(T,k),tc,-400+i*250) for i,k in enumerate(('BC','N','R'))]; mm=tx(m,'T_Ground_R',mu,600)
        d=cu(m,'return UV*%s;'%('7.3' if nm=='M_Rock' else '5.1'),{'UV':(tc,'')},F2,-1300,800); dn=tx(m,'T_Detail_N',d,850); nn=cu(m,'return normalize(float3(N.xy+D.xy*.7,N.z));',{'N':(n,'RGB'),'D':(dn,'RGB')},F3,-300,300); bc=cu(m,code,{'C':(c,'RGB'),'R':(r,'R'),'M':(mm,'R'),'N':(vn,''),'P':(wp,'')},F3,-300,0); sp_=E(m,unreal.MaterialExpressionConstant,-300,700); sp_.set_editor_property('r',.3); done(m,base_color=bc,normal=nn,roughness=r,specular=sp_)
    # the sign on the gate: worn bright paint on a dark plate, with a little light of its own after dark
    for nm,col,wear,ro,gl in(('M_SignBoard',(.011,.012,.014),(.06,.032,.02),.6,0.),('M_SignLetter',(1.0,.17,.004),(.16,.07,.03),.5,1.)):
        m=new(nm); tc=E(m,unreal.MaterialExpressionTextureCoordinate,-1500,0); u=cu(m,'return UV*1.3;',{'UV':(tc,'')},F2,-1300,0); u2=cu(m,'return UV.yx*3.1+.37;',{'UV':(tc,'')},F2,-1300,200); a,b=tx(m,'T_Ground_R',u,0),tx(m,'T_Ground_R',u2,250)
        k=cu(m,'float w=smoothstep(%g,%g,A*.62+B*.38); return lerp(float3(%g,%g,%g)*lerp(.88,1.1,B),float3(%g,%g,%g),w*%g);'%((.70,.84)+col+wear+(.7,) if gl else (.80,.94)+col+wear+(.5,)),{'A':(a,'R'),'B':(b,'R')},F3,-300,0)
        q=E(m,unreal.MaterialExpressionConstant,-300,300); q.set_editor_property('r',ro); kw=dict(base_color=k,roughness=q)
        if gl:
            n_=E(m,unreal.MaterialExpressionCollectionParameter,-700,500); n_.set_editor_property('collection',unreal.load_asset(G+'/Materials/MPC_Sky')); n_.set_editor_property('parameter_name','Night'); kw['emissive_color']=cu(m,'return C*lerp(.10,.16,N);',{'C':(k,''),'N':(n_,'')},F3,-100,450)
        done(m,**kw)
    d=unreal.load_asset(G+'/Materials/M_Dust')                            # dust has no light of its own after dark
    if d:
        q=E(d,unreal.MaterialExpressionCollectionParameter,-900,600); q.set_editor_property('collection',unreal.load_asset(G+'/Materials/MPC_Sky')); q.set_editor_property('parameter_name','Night')
        unreal.MaterialEditingLibrary.connect_material_property(cu(d,'return float3(.060,.055,.049)*lerp(1.0,.03,saturate(N));',{'N':(q,'')},F3,-500,600),'',unreal.MaterialProperty.MP_EMISSIVE_COLOR); unreal.MaterialEditingLibrary.recompile_material(d)
    m=new('M_Leaf'); m.set_editor_property('two_sided',True); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    v=E(m,unreal.MaterialExpressionVertexColor,-900,0); w=E(m,unreal.MaterialExpressionWorldPosition,-900,500); w.set_editor_property('world_position_shader_offset',unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS); t=E(m,unreal.MaterialExpressionTime,-900,620)
    c=cu(m,'return V*V*float3(0.80,0.74,0.80);',{'V':(v,'')},F3,-600,0); s=cu(m,'return V*V*float3(0.85,0.95,0.38);',{'V':(v,'')},F3,-600,150); rr=E(m,unreal.MaterialExpressionConstant,-600,300); rr.set_editor_property('r',.62); sp_=E(m,unreal.MaterialExpressionConstant,-600,380); sp_.set_editor_property('r',.25)
    o=cu(m,'float h=saturate(P.z/900.0); float a=sin(T*.8+P.x*0.003+P.y*0.004); float b=sin(T*3.1+P.x*0.05+P.z*0.04)+.5*sin(T*5.3+P.y*0.07-P.z*0.03); return float3(a*5.0*h+b*.9*(.2+h),a*3.5*h+b*.8*(.2+h),b*.7*(.2+h));',{'P':(w,''),'T':(t,'')},F3,-600,500); done(m,base_color=c,subsurface_color=s,roughness=rr,specular=sp_,world_position_offset=o)
    m=new('M_MapField','/TwigHut/'); wp=E(m,unreal.MaterialExpressionWorldPosition,-900,0); c=cu(m,'float w=smoothstep(-14.0,-16.0,P.y+13385.0+sin(P.x*.31)*1.6+sin(P.x*.83)*.7); float n=frac(sin(dot(floor(P.xy*3.0),float2(12.9,78.2)))*43758.5); return lerp(float3(.085,.090,.030),float3(.022,.034,.012),w)*(.75+.5*n);',{'P':(wp,'')},F3,-500,0); rr=E(m,unreal.MaterialExpressionConstant,-500,200); rr.set_editor_property('r',.95); done(m,base_color=c,roughness=rr)
    eal.save_directory(G+'/Materials',True,True); eal.save_directory(G+'/TwigHut',True,True); hold(['Materials/'+p.split('/')[-1].split('.')[0] for p in eal.list_assets(G+'/Materials',True)]+['TwigHut/M_MapField'],T00)
    open(vf,'w').write(VER); L('materials')
def slotmat():
    """the dark inside a slot"""
    if eal.does_asset_exist(G+'/Materials/M_Slot'): return
    m=tools.create_asset('M_Slot',G+'/Materials',unreal.Material,unreal.MaterialFactoryNew()); mel=unreal.MaterialEditingLibrary; m.set_editor_property('used_with_nanite',True); m.set_editor_property('used_with_instanced_static_meshes',True)
    for v,q in((.002,'BASE_COLOR'),(0.,'SPECULAR'),(1.,'ROUGHNESS')): e=mel.create_material_expression(m,unreal.MaterialExpressionConstant,-300,0); e.set_editor_property('r',v); mel.connect_material_property(e,'',getattr(unreal.MaterialProperty,'MP_'+q))
    mel.recompile_material(m); eal.save_directory(G+'/Materials',True,True)
import time as tm_
T00=tm_.time()
def hold(ps,t0):
    """another copy of the game locks files: keep at it until every one of these is really on disk"""
    C=B+'/Unreal/ConcreteMaze/Content/Maze/'; t=tm_.time()-1; left=[p for p in ps if not p.startswith('Materials/') or p.split('/')[1] in('M_Field','M_SignBoard','M_SignLetter','M_Dust')]
    for k in range(240):
        rest=[]
        for p in left:                                                    # written again in full, after everything was set on it
            f=C+p+'.uasset'; eal.save_asset(G+'/'+p,False)
            if not(os.path.exists(f) and os.path.getmtime(f)>=t): rest.append(p)
        left=rest
        if not left: L('on disk',len(ps)); return
        L('waiting for locked files',len(left),left[:3]); tm_.sleep(5)
    raise RuntimeError('LOCKED '+str(left[:4]))
def main():
    info=json.load(open(O+'/big/meshes_big.json')); SRC={n:O+'/big/'+n+'.glb' for n in info}; gl={}
    for f in glob.glob(O+'/glade/meshes_glade_*.json'): gl.update(json.load(open(f)))
    SRC.update({n:O+'/glade/'+n+'.glb' for n in gl}); info.update(gl); materials(); slotmat()
    old=json.load(open(O+'/meshes.json')); scene=json.load(open(O+'/scene_glade.json')); BLD=json.load(open(O+'/boulders.json'))
    sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    les=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); eas=unreal.get_editor_subsystem(unreal.EditorActorSubsystem); mp=G+'/Maps/Maze'
    stamp=G+'/Meshes/'; redo=B+'/scripts/glade_stamp.json'; was=json.load(open(redo)) if os.path.exists(redo) else {}; now={n:os.path.getmtime(SRC[n]) for n in gl}; miss=[n for n in info if not eal.does_asset_exist(G+'/Meshes/'+n) or (n in gl and was.get(n)!=now[n])]
    for n in miss:
        if eal.does_asset_exist(G+'/Meshes/'+n): eal.delete_asset(G+'/Meshes/'+n)
    fresh=set(miss)
    if miss:
        ts=[]
        for n in miss:
            t=unreal.AssetImportTask(); t.filename=SRC[n]; t.destination_path=G+'/ImportTmp'; t.automated=True; t.replace_existing=True; t.save=False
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
        if n not in fresh: M[n]=unreal.load_asset(G+'/Meshes/'+n); continue
        s=unreal.load_asset(G+'/Meshes/'+n); M[n]=s; b=s.get_bounding_box(); ex=(d['min'][0]*100,-d['max'][1]*100,d['min'][2]*100)
        if max(abs(b.min.x-ex[0]),abs(b.min.y-ex[1]),abs(b.min.z-ex[2]))>3: L('AXIS?',n,b.min,ex)
        for i,q in enumerate(s.get_editor_property('static_materials')):
            k=str(q.get_editor_property('material_slot_name')); k=k if eal.does_asset_exist(G+'/Materials/'+k) else d['mats'][min(i,len(d['mats'])-1)]
            if n=='SM_SinkCurb' and 'Concrete' in k: k='M_Ground'
            s.set_material(i,unreal.load_asset(G+'/Materials/'+k))
        ns=s.get_editor_property('nanite_settings'); ns.set_editor_property('enabled',True)
        if n in gl and ('M_Leaf' in d['mats'] or 'M_Grass' in d['mats']):
            for k_,v_ in(('shape_preservation',getattr(getattr(unreal,'NaniteShapePreservation',None),'PRESERVE_AREA',None)),('preserve_area',True)):
                try: ns.set_editor_property(k_,v_); break
                except Exception: pass
        if d.get('trimesh'):                                          # what you walk on must be exactly what you see
            for k_,v_ in(('fallback_target',unreal.NaniteFallbackTarget.PERCENT_TRIANGLES),('fallback_percent_triangles',1.0),('fallback_relative_error',0.0)):
                try: ns.set_editor_property(k_,v_)
                except Exception as x_: L('fallback',k_,x_)
        sub.set_nanite_settings(s,ns,True); sub.remove_collisions(s)
        if d.get('hull'): L('hull',n,sub.set_convex_decomposition_collisions(s,5,24,60000))
        if d.get('trimesh'): s.get_editor_property('body_setup').set_editor_property('collision_trace_flag',unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        if d['boxes']: unreal.MazeInstances.set_mesh_boxes(s,[unreal.Box(unreal.Vector(a[0]*100,-b_[1]*100,a[2]*100),unreal.Vector(b_[0]*100,-a[1]*100,b_[2]*100)) for a,b_ in d['boxes']])
    for n in old:
        if n not in M and eal.does_asset_exist(G+'/Meshes/'+n): M[n]=unreal.load_asset(G+'/Meshes/'+n)
    eal.save_directory(G+'/Meshes',True,True); hold(['Meshes/'+n for n in miss],T00)          # never a new level on old ground
    json.dump(now,open(redo,'w')); real=lambda n: n.replace('SM_ShiftWall','SM_RiseWall').replace('SM_Boulder','SM_Crag')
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
    def tilt(t):
        up=unreal.Vector(t[7],-t[8],1.); a=math.radians(-t[3]); return unreal.MathLibrary.make_rot_from_zx(up,unreal.Vector(math.cos(a),math.sin(a),0.))
    SOLID=('SM_Wall','SM_Pillar','SM_DoorFrame'); cull={'SM_GrassStrip':8000,'SM_Rubble':6000,'SM_GrassPatch':11000,'SM_VineRope':26000,'SM_ShiftRail':9000,'SM_SwingRail':9000,'SM_SinkCurb':9000,'SM_Tuft':26000,'SM_WoodTuft':14000,'SM_Litter':7000,'SM_Fern':14000,'SM_Stones':16000}
    for n,l in scene['statics'].items():
        a=sp(unreal.MazeInstances,lab=n.replace('SM_','Set_'),fold='Maze/Static'); k=next((v for q,v in cull.items() if n.startswith(q)),0)
        tr=[unreal.Transform(V(*t[:3]),Y(-t[3]) if len(t)<9 else tilt(t),unreal.Vector(t[4],t[5],.3 if n=='SM_Ground' else t[6])) for t in l]
        hit=n.startswith(SOLID) or n in BLD or bool(info.get(n,{}).get('boxes') or info.get(n,{}).get('hull') or info.get(n,{}).get('trimesh'))
        leafy=n in gl and not n.startswith(('SM_Rock','SM_Field','SM_Log','SM_Pocket','SM_Door','SM_Sink','SM_Land')); small=leafy or n.startswith(('SM_GrassPatch','SM_GrassStrip','SM_Rubble','SM_ShiftRail','SM_SwingRail','SM_SinkCurb','SM_SinkGuide','SM_VineRope','SM_Ivy','SM_Ground','SM_Field'))
        a.setup(M[real(n)],tr,hit,not n.startswith(('SM_GrassPatch','SM_Rubble','SM_ShiftRail','SM_SwingRail','SM_SinkCurb','SM_Tuft','SM_WoodTuft','SM_Litter','SM_Field')),k,not small)
    # bounced light sees the floor as a few big slabs just under it, not as forty thousand tiles
    cb=unreal.load_asset('/Engine/BasicShapes/Cube'); sl={'M_Ground':[]}; yh=scene['maze']['YH']
    for i in range(-36,37):
        for j in range(-36,37):
            x,y=i*43.,j*43.
            if math.hypot(x,y)<1470: (sl['M_Ground'] if max(abs(x),abs(y))>yh-22 else []).append(unreal.Transform(V(x,y,-.46),Y(0),unreal.Vector(43,43,.6)))
    for k,t in sl.items(): a=sp(unreal.MazeInstances,lab='Set_Slab_'+k[2:],fold='Maze/Static'); a.setup(cb,t,False,False,0,True); a.get_component_by_class(unreal.InstancedStaticMeshComponent).set_material(0,unreal.load_asset(G+'/Materials/'+k))
    pl=unreal.load_asset('/Engine/BasicShapes/Plane'); a=sp(unreal.MazeInstances,lab='Set_Underlay',fold='Maze/Static'); a.setup(pl,[unreal.Transform(unreal.Vector(0,0,-9),Y(0),unreal.Vector(9000,9000,1))],False,False,0,False); a.get_component_by_class(unreal.InstancedStaticMeshComponent).set_material(0,unreal.load_asset(G+'/Materials/M_Ground'))
    K=unreal.MazeMoverKind; si=0; di=0; paint=[unreal.load_asset(G+'/Materials/MI_TitlePaint_%d'%i) for i in(0,1)]
    for m in scene['movers']:
        a=sp(unreal.MazeMover,V(*m['a'][:3]),Y(-m['a'][3]),m['name'],'Maze/Moving/'+m['kind']); a.get_editor_property('body').set_static_mesh(M[real(m['mesh'])]); sc=m.get('scale',1)
        if m.get('steel'): a.get_editor_property('steel').set_static_mesh(M[m['steel']])
        a.set_actor_scale3d(unreal.Vector(sc*m.get('sx',1),sc*m.get('sy',1),sc))
        if m.get('bolts'): a.get_editor_property('bolts').set_static_mesh(M[m['bolts']]); a.set_editor_property('bolt_back',-143. if m['bolts'].endswith('_L') else 143.); a.get_editor_property('steel').set_cast_shadow(False); a.get_editor_property('bolts').set_cast_shadow(False)
        for k,v in(('kind',{'door':K.DOOR,'slide':K.SLIDE,'sink':K.SINK,'swing':K.SWING}[m['kind']]),('loc_a',V(*m['a'][:3])),('loc_b',V(*m['b'][:3])),('yaw_a',-m['a'][3]),('yaw_b',-m['b'][3]),('ambient',bool(m['amb']))): a.set_editor_property(k,v)
        if m.get('pivot'): a.set_editor_property('pivot',V(m['pivot'][0],m['pivot'][1],0)); a.set_editor_property('reach',m['reach']*100)
        if m['kind']=='door': a.set_editor_property('lead',m['name'].endswith('LeafL'))
        if m['kind']=='door': a.set_editor_property('duration',8.0); a.set_editor_property('delay',min(di//2,8)*.35); di+=1
        else: a.set_editor_property('duration',{'slide':7.5,'sink':9.0,'swing':7.0}[m['kind']]*(1.2 if sc>1 else 1)); a.set_editor_property('delay',(si*37%23)*.26); si+=1
    K2=scene['maze']['YK']*100; YH=scene['maze']['YH']*100
    for a in eas.get_all_level_actors():
        if a.get_actor_label()=='MenuCam': at=unreal.Vector(2.5*K2,YH-14.7*K2,165); a.set_actor_location_and_rotation(at,unreal.MathLibrary.make_rot_from_x(unreal.Vector(2.35*K2,YH-1.15*K2,165+.339*13.55*K2)-at),False,True)
    fl=sp(unreal.MazeFloor,unreal.Vector(0,0,-100),lab='Floor',fold='Maze'); import array
    n_=scene['land']['n']; h_=array.array('f'); h_.frombytes(open(O+'/land.f32','rb').read()); assert len(h_)==n_*n_
    fl.set_editor_property('land',[h_[i*n_+(n_-1-j)]*100. for j in range(n_) for i in range(n_)]); fl.set_editor_property('land_n',n_); fl.set_editor_property('land_step',scene['land']['step']*100.)
    for a in eas.get_all_level_actors():
        if a.get_class().get_name()=='PlayerStart': q=a.get_actor_location(); a.set_actor_location(unreal.Vector(q.x,q.y,92.+scene['start_z']*100+4),False,True)
    sp(unreal.MazePlates,lab='Plates',fold='Maze')
    wv=lambda p:[V(c[0],c[1],0) for c in p]; spots=[unreal.Vector(230,250,95)]; runs=[]
    for p in(scene['routeA'],scene['routeB']):
        p=[q for q in p if math.hypot(*q[:2])<1230 and max(abs(q[0]),abs(q[1]))>scene['maze']['YH']+6]; i=2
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
    
    for k_ in range(240):
        if les.save_current_level(): break
        L('waiting for the level file'); tm_.sleep(5)
    else: raise RuntimeError('LOCKED level')
    eal.save_directory(G+'/Maps',False,True); L('LEVEL SAVED actors',len(eas.get_all_level_actors()))
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
