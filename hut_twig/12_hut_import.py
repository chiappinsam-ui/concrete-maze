"""Imports the hut into /Game/Maze/TwigHut. Run by the editor: -ExecutePythonScript=.../12_hut_import.py   Only ever writes to that folder and the SW_Clack sounds."""
import unreal,json,os,traceback
H=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); G='/Game/Maze/TwigHut'; TMP=G+'/Tmp'
L=lambda *a: unreal.log('HUTBUILD '+' '.join(str(x) for x in a))
eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); P=unreal.MaterialProperty; O=unreal.CustomMaterialOutputType; ST=unreal.MaterialSamplerType
def imp(files,dst):
    ts=[]
    for f in files: t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False; ts.append(t)
    tools.import_asset_tasks(ts)
def E(m,c,x,y,**k):
    e=mel.create_material_expression(m,c,x,y)
    for a,v in k.items(): e.set_editor_property(a,v)
    return e
def cust(m,code,inp,out,x,y):
    q=[]
    for n,s,p in inp: c=unreal.CustomInput(); c.set_editor_property('input_name',n); q.append(c)
    e=E(m,unreal.MaterialExpressionCustom,x,y,code=code,output_type=out,inputs=q)
    for n,s,p in inp:
        if not mel.connect_material_expressions(s,p,e,n): L('LINK?',m.get_name(),n)
    return e
def mat(n):
    p=G+'/'+n; m=unreal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset(n,G,unreal.Material,unreal.MaterialFactoryNew()); mel.delete_all_material_expressions(m)
    for u in('used_with_nanite','used_with_instanced_static_meshes'): m.set_editor_property(u,True)
    return m
def main():
    if not eal.does_directory_exist(G): eal.make_directory(G)
    imp([H+'/textures/T_Bark_%s.png'%k for k in('BC','N','R')],G); tx={}
    for k in('BC','N','R'):
        t=unreal.load_asset(G+'/T_Bark_'+k); tx['T_Bark_'+k]=t
        if k=='N': t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP); t.set_editor_property('srgb',False)
        elif k=='R': t.set_editor_property('srgb',False); t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS)
        else: t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_BC7)
    for n in('T_Detail_M','T_Detail_N'): tx[n]=unreal.load_asset('/Game/Maze/Textures/'+n)
    def samp(m,t,st,x,y,uv=None):
        s=E(m,unreal.MaterialExpressionTextureSample,x,y,texture=tx[t],sampler_type=st)
        if uv: mel.connect_material_expressions(uv,'',s,'UVs')
        return s
    def fin(m,**k):
        for a,(e,o) in k.items(): mel.connect_material_property(e,o,getattr(P,'MP_'+a))
        mel.recompile_material(m); M[m.get_name()]=m
    con=lambda m,v,x,y: E(m,unreal.MaterialExpressionConstant,x,y,r=float(v)); M={}; VC=unreal.MaterialExpressionVertexColor; TC=unreal.MaterialExpressionTextureCoordinate
    m=mat('M_HutTwig'); v=E(m,VC,-900,-200); b=samp(m,'T_Bark_BC',ST.SAMPLERTYPE_COLOR,-900,0); n=samp(m,'T_Bark_N',ST.SAMPLERTYPE_NORMAL,-900,250); r=samp(m,'T_Bark_R',ST.SAMPLERTYPE_MASKS,-900,500)
    fin(m,BASE_COLOR=(cust(m,'return V*V*T*2.3;',[('V',v,''),('T',b,'RGB')],O.CMOT_FLOAT3,-500,-100),''),NORMAL=(n,'RGB'),ROUGHNESS=(r,'R'),SPECULAR=(con(m,.25,-500,300),''))
    for name,til,lo,hi,rgh,nk in(('M_HutMud',1.3,.35,1.35,.93,1.1),('M_MapStone',.9,.55,.95,.72,.9)):
        m=mat(name); v=E(m,VC,-900,-200); uv=E(m,TC,-1200,100,u_tiling=til,v_tiling=til); d=samp(m,'T_Detail_M',ST.SAMPLERTYPE_MASKS,-900,0,uv); n=samp(m,'T_Detail_N',ST.SAMPLERTYPE_NORMAL,-900,250,uv)
        fin(m,BASE_COLOR=(cust(m,'return V*V*lerp(%f,%f,D);'%(lo,hi),[('V',v,''),('D',d,'R')],O.CMOT_FLOAT3,-500,-100),''),NORMAL=(cust(m,'return normalize(float3(N.xy*%f,N.z));'%nk,[('N',n,'RGB')],O.CMOT_FLOAT3,-500,250),''),ROUGHNESS=(cust(m,'return saturate(%f+(D-.5)*.35);'%rgh,[('D',d,'G')],O.CMOT_FLOAT1,-500,80),''),SPECULAR=(con(m,.3,-500,400),''))
    # clay, with a line scored for every place a wall can stand. UV counts cells.
    m=mat('M_MapClay'); v=E(m,VC,-900,-200); uv=E(m,TC,-1300,100); u2=E(m,TC,-1200,250,u_tiling=.11,v_tiling=.11); d=samp(m,'T_Detail_M',ST.SAMPLERTYPE_MASKS,-900,0,u2); n=samp(m,'T_Detail_N',ST.SAMPLERTYPE_NORMAL,-900,250,u2)
    g='UV.y=1-UV.y; float2 w=UV+.035*float2(sin(UV.y*2.1)+.5*sin(UV.y*5.3),sin(UV.x*1.9)+.5*sin(UV.x*4.7)); float2 q=abs(frac(w+.5)-.5); float in_=step(.5,UV.x)*step(.5,UV.y)*step(UV.x,30.5)*step(UV.y,30.5); '
    fin(m,BASE_COLOR=(cust(m,g+'float2 f=max(fwidth(UV),.0005); float2 l=1-smoothstep(.016,.016+f*1.5+.014,q); float k=max(l.x,l.y)*in_; float2 c=abs(UV-15.5); float y=step(max(c.x,c.y),1.5); return V*V*lerp(.75,1.15,D)*lerp(1,.34,k)*lerp(float3(1,1,1),float3(.72,.86,.55),y);',[('UV',uv,''),('V',v,''),('D',d,'R')],O.CMOT_FLOAT3,-500,-100),''),NORMAL=(cust(m,g+'float2 s=frac(w+.5)-.5; float2 e=sign(s)*smoothstep(.055,.02,q)*smoothstep(0,.012,q)*in_; return normalize(float3(N.xy*.8-e*.55,N.z));',[('UV',uv,''),('N',n,'RGB')],O.CMOT_FLOAT3,-500,250),''),ROUGHNESS=(con(m,.88,-500,100),''),SPECULAR=(con(m,.25,-500,400),''))
    m=mat('M_HutLeaf'); m.set_editor_property('two_sided',True); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE); v=E(m,VC,-900,0); fin(m,BASE_COLOR=(cust(m,'return V*V;',[('V',v,'')],O.CMOT_FLOAT3,-500,0),''),SUBSURFACE_COLOR=(cust(m,'return V*V*.6;',[('V',v,'')],O.CMOT_FLOAT3,-500,150),''),ROUGHNESS=(con(m,.75,-500,300),''),SPECULAR=(con(m,.2,-500,380),''))
    m=mat('M_HutWax'); v=E(m,VC,-900,0); fin(m,BASE_COLOR=(cust(m,'return V*V;',[('V',v,'')],O.CMOT_FLOAT3,-500,0),''),EMISSIVE_COLOR=(E(m,unreal.MaterialExpressionConstant3Vector,-500,200,constant=unreal.LinearColor(1.6,.75,.28,1)),''),ROUGHNESS=(con(m,.5,-500,300),''))
    m=mat('M_HutFlame'); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT); fin(m,EMISSIVE_COLOR=(E(m,unreal.MaterialExpressionConstant3Vector,-500,200,constant=unreal.LinearColor(26,11,3,1)),''))
    m=mat('M_HutGlass'); m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property('translucency_lighting_mode',unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING); fin(m,BASE_COLOR=(E(m,unreal.MaterialExpressionConstant3Vector,-500,0,constant=unreal.LinearColor(.25,.28,.24,1)),''),ROUGHNESS=(con(m,.12,-500,150),''),OPACITY=(con(m,.10,-500,250),''),EMISSIVE_COLOR=(E(m,unreal.MaterialExpressionConstant3Vector,-500,350,constant=unreal.LinearColor(.55,.24,.07,1)),''))
    # the yard's grass, flattened where the hut stands. Same wind as M_Grass.
    m=mat('M_HutGrass'); m.set_editor_property('two_sided',True); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE); v=E(m,VC,-900,0); w=E(m,unreal.MaterialExpressionWorldPosition,-900,500,world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS); t=E(m,unreal.MaterialExpressionTime,-900,620); a=E(m,unreal.MaterialExpressionVectorParameter,-900,720,parameter_name='HutAt',default_value=unreal.LinearColor(1200,-1200,0,0))
    wpo='float h=saturate(P.z/45.0); h*=h; float a=sin(T*1.7+P.x*0.012+P.y*0.017)+0.5*sin(T*4.1+P.x*0.05-P.y*0.043); float3 o=float3(a*2.6,a*1.5,-abs(a)*0.5)*h; float2 q=P.xy-A.xy; float e=10*sin(P.x*.07)+8*sin(P.y*.09+P.x*.03); float in_=max(abs(q.x)-238-e*.5,max(-350-q.y,q.y-148-e*.5)); float path=max(abs(q.x)-78-e,max(-(q.y-100),q.y-250-e)); float d=min(in_,path); float k=1-smoothstep(-4,16,d); float tr=1-smoothstep(16,75,d); o.z-=k*(P.z+14)+(1-k)*tr*P.z*.55; o.xy*=1-k; return o;'
    fin(m,BASE_COLOR=(cust(m,'return V*V*float3(0.80,0.72,0.80);',[('V',v,'')],O.CMOT_FLOAT3,-600,0),''),SUBSURFACE_COLOR=(cust(m,'return V*V*float3(0.75,0.80,0.40);',[('V',v,'')],O.CMOT_FLOAT3,-600,150),''),ROUGHNESS=(con(m,.68,-600,300),''),SPECULAR=(con(m,.22,-600,380),''),WORLD_POSITION_OFFSET=(cust(m,wpo,[('P',w,''),('T',t,''),('A',a,'')],O.CMOT_FLOAT3,-600,500),''))
    L('materials',len(M))
    # ---- meshes
    info=json.load(open(H+'/export/hut.json')); 
    if eal.does_directory_exist(TMP): eal.delete_directory(TMP)
    imp([H+'/export/%s.glb'%n for n in info],TMP); found={}
    for p in eal.list_assets(TMP,True):
        q=unreal.load_asset(p.split('.')[0])
        if isinstance(q,unreal.StaticMesh): found[q.get_name()]=p.split('.')[0]
    sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem); V=unreal.Vector; B=lambda x0,y0,z0,x1,y1,z1: unreal.Box(V(x0,y0,z0),V(x1,y1,z1))
    roof=[]
    for s in(-1,1):
        for k in range(6): a,b=k*44,(k+1)*44; z=212+124*(1-(a+b)/2/220); roof.append(B(min(s*a,s*b),-375,z+4,max(s*a,s*b),180,z+34))
    gab=[B(-w,y0,z,w,y1,z+22) for y0,y1 in((-358,-342),(132,148)) for w,z in((205,212),(168,234),(130,256),(92,278),(54,300))]
    box={'SM_Hut':[B(-228,-358,-10,-212,148,216),B(212,-358,-10,228,148,216),B(-228,-358,-10,228,-342,216),B(-228,132,-10,-79,148,216),B(79,132,-10,228,148,216),B(-228,132,226,228,148,240),B(145,-122,0,179,-88,41),B(-180,-195,0,-140,-155,24),B(-212,-350,0,-104,-215,78),B(104,-350,0,212,-215,78)]+roof+gab,'SM_MapTable':[B(-101,-101,-82,101,101,1),B(-104,-104,-8,104,104,3)]}
    for n,d in info.items():
        k=found.get(n) or next((v for q,v in found.items() if n in q),None)
        if not k: L('MISSING',n); continue
        dst=G+'/'+n
        if eal.does_asset_exist(dst): eal.delete_asset(dst)
        eal.rename_asset(k,dst); s=unreal.load_asset(dst); b=s.get_bounding_box(); ex=(d['min'][0]*100,-d['max'][1]*100,d['min'][2]*100); err=max(abs(b.min.x-ex[0]),abs(b.min.y-ex[1]),abs(b.min.z-ex[2]))
        for i,q in enumerate(s.get_editor_property('static_materials')):
            w=str(q.get_editor_property('material_slot_name')); mm=M.get(w)
            if not mm: L('slot?',n,i,w,d['mats']); mm=M[d['mats'][min(i,len(d['mats'])-1)]]
            s.set_material(i,mm)
        ns=s.get_editor_property('nanite_settings'); ns.set_editor_property('enabled',n!='SM_HutLantern')
        if n in('SM_Hut','SM_HutFloor'):
            for a,c in(('shape_preservation',getattr(getattr(unreal,'NaniteShapePreservation',None),'PRESERVE_AREA',None)),('preserve_area',True)):
                try: ns.set_editor_property(a,c); break
                except Exception: pass
        sub.set_nanite_settings(s,ns,True); sub.remove_collisions(s)
        if n in box: unreal.MazeInstances.set_mesh_boxes(s,box[n])
        L(n,'off by %.2f cm'%err,'tris',s.get_num_triangles(0),'boxes',len(box.get(n,[])))
    if eal.does_directory_exist(TMP): eal.delete_directory(TMP)
    w=sorted(f for f in os.listdir(H+'/wav') if f.endswith('.wav')); imp([H+'/wav/'+f for f in w],'/Game/Maze/Audio'); 
    for f in w: eal.save_asset('/Game/Maze/Audio/'+f[:-4],False)
    eal.save_directory(G,False,True); L('sounds',len(w))
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
unreal.SystemLibrary.quit_editor()
