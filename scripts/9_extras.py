
import unreal,json,os,traceback
B='C:/Users/Sam/Documents/ConcreteMaze'; G='/Game/Maze'
L=lambda *a: unreal.log('EXTRAS '+' '.join(str(x) for x in a))
eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); P=unreal.MaterialProperty; F1,F3=unreal.CustomMaterialOutputType.CMOT_FLOAT1,unreal.CustomMaterialOutputType.CMOT_FLOAT3
def mat(name,d): 
    p=d+'/'+name; m=unreal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset(name,d,unreal.Material,unreal.MaterialFactoryNew()); mel.delete_all_material_expressions(m); return m
def E(m,c,x,y,**k):
    e=mel.create_material_expression(m,c,x,y)
    for a,v in k.items(): e.set_editor_property(a,v)
    return e
def cust(m,code,inp,out,x,y):
    q=[]
    for i in inp: c=unreal.CustomInput(); c.set_editor_property('input_name',i); q.append(c)
    return E(m,unreal.MaterialExpressionCustom,x,y,code=code,output_type=out,inputs=q)
def task(f,dst,opt=None):
    t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False
    if opt: t.options=opt
    return t
def main():
    # ---- sky
    pc=G+'/Materials/MPC_Sky'; mpc=unreal.load_asset(pc) if eal.does_asset_exist(pc) else tools.create_asset('MPC_Sky',G+'/Materials',unreal.MaterialParameterCollection,unreal.MaterialParameterCollectionFactoryNew())
    if not len(mpc.get_editor_property('scalar_parameters')): s=unreal.CollectionScalarParameter(); s.set_editor_property('parameter_name','Night'); s.set_editor_property('default_value',0.0); mpc.set_editor_property('scalar_parameters',[s])
    m=mat('M_SkyDome',G+'/Materials'); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property('two_sided',True); m.set_editor_property('is_sky',True)
    v=E(m,unreal.MaterialExpressionSkyAtmosphereViewLuminance,-900,-200); d0=E(m,unreal.MaterialExpressionSkyAtmosphereLightDiskLuminance,-900,-80); d1=E(m,unreal.MaterialExpressionSkyAtmosphereLightDiskLuminance,-900,20,light_index=1); cv=E(m,unreal.MaterialExpressionCameraVectorWS,-900,140); n=E(m,unreal.MaterialExpressionCollectionParameter,-900,260,collection=mpc); n.set_editor_property('parameter_name','Night'); tm=E(m,unreal.MaterialExpressionTime,-900,360)
    c=cust(m,"""float3 V=normalize(-C); float3 sum=0;
for(int k=0;k<2;k++){ float S=k==0?95.0:210.0; float3 p=V*S+k*17.3; float3 i=floor(p), f=frac(p)-.5; float3 h=frac(sin(float3(dot(i,float3(127.1,311.7,74.7)),dot(i,float3(269.5,183.3,246.1)),dot(i,float3(113.5,271.9,124.6))))*43758.5453);
 float on=step(k==0?.982:.972,h.x); float d=length(f-(h.yzx-.5)*.5); float tw=.8+.2*sin(T*(1.5+3*h.y)+h.z*40); sum+=on*smoothstep(k==0?.13:.17,0.0,d)*tw*(k==0?1.0:.32)*lerp(float3(.75,.85,1.15),float3(1.15,.95,.75),h.y); }
return (A+D0+D1+sum*N*N*3.0*saturate(V.z*4.0));""",['A','D0','D1','C','N','T'],F3,-450,0)
    for s,i in((v,'A'),(d0,'D0'),(d1,'D1'),(cv,'C'),(n,'N'),(tm,'T')): L('link',i,mel.connect_material_expressions(s,'',c,i))
    mel.connect_material_property(c,'',P.MP_EMISSIVE_COLOR); mel.recompile_material(m)
    # ---- flashlight
    D=G+'/Props'; info=json.load(open(B+'/flashlight/info.json'))['mat']; mats={}
    for k,q in info.items():
        m=mat('M_'+k,D); mel.set_material_usage(m,unreal.MaterialUsage.MATUSAGE_NANITE)
        c=E(m,unreal.MaterialExpressionConstant3Vector,-400,0,constant=unreal.LinearColor(*(q['col'][:3]),1)); mel.connect_material_property(c,'',P.MP_BASE_COLOR)
        for val,pr,y in((q['rough'],P.MP_ROUGHNESS,200),(q['metal'] if k!='FL_Reflector' else .9,P.MP_METALLIC,300)): e=E(m,unreal.MaterialExpressionConstant,-400,y,r=float(val)); mel.connect_material_property(e,'',pr)
        glow={'FL_Glass':(6.0,5.6,4.8),'FL_LED':(30.0,27.0,20.0),'FL_Reflector':(1.2,1.1,.95)}.get(k)
        if glow: e=E(m,unreal.MaterialExpressionConstant3Vector,-400,450,constant=unreal.LinearColor(*glow,1)); mel.connect_material_property(e,'',P.MP_EMISSIVE_COLOR)
        mel.recompile_material(m); mats[k]=m
    unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
    o=unreal.FbxImportUI(); o.set_editor_property('automated_import_should_detect_type',False); o.import_materials=False; o.import_textures=False; o.import_as_skeletal=False; o.import_mesh=True; o.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
    d=o.static_mesh_import_data; d.set_editor_property('combine_meshes',True); d.set_editor_property('auto_generate_collision',False); d.set_editor_property('generate_lightmap_u_vs',False); d.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    try: d.set_editor_property('build_nanite',True)
    except Exception as e: L('nanite',e)
    tools.import_asset_tasks([task(B+'/flashlight/SM_Flashlight.fbx',D,o)]); sm=unreal.load_asset(D+'/SM_Flashlight')
    ns=sm.get_editor_property('nanite_settings'); ns.set_editor_property('enabled',True); ns.set_editor_property('fallback_percent_triangles',.02) if hasattr(ns,'fallback_percent_triangles') else None; sm.set_editor_property('nanite_settings',ns)
    for i,s in enumerate(sm.static_materials):
        k=str(s.get_editor_property('imported_material_slot_name')) if hasattr(s,'imported_material_slot_name') else str(s.material_slot_name); k=k if k in mats else str(s.material_slot_name); L('slot',i,k); sm.set_material(i,mats[k])
    b=sm.get_bounds(); L('flashlight',b.origin,b.box_extent,[str(s.material_interface.get_name()) for s in sm.static_materials])
    tools.import_asset_tasks([task(B+'/audio/final/SW_Torch_%s.wav'%k,G+'/Audio') for k in('On','Off')])
    eal.save_directory(G+'/Props',False,True); eal.save_directory(G+'/Materials',False,True); eal.save_directory(G+'/Audio',False,True)
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
unreal.SystemLibrary.quit_editor()
