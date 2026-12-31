import unreal,json,os,traceback
B='C:/Users/Sam/Documents/ConcreteMaze'; G='/Game/Maze'; D=G+'/Hut'; S=B+'/hut/'
L=lambda *a: unreal.log('HUTBUILD '+' '.join(str(x) for x in a))
eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); P=unreal.MaterialProperty; ST=unreal.MaterialSamplerType
def task(f,dst,opt=None):
    t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False
    if opt: t.options=opt
    return t
def E(m,c,x,y,**k):
    e=mel.create_material_expression(m,c,x,y)
    for a,v in k.items(): e.set_editor_property(a,v)
    return e
def mat(n):
    p=D+'/'+n; m=unreal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset(n,D,unreal.Material,unreal.MaterialFactoryNew()); mel.delete_all_material_expressions(m)
    for u in('used_with_nanite','used_with_instanced_static_meshes'): m.set_editor_property(u,True)
    return m
def main():
    if not eal.does_directory_exist(D): eal.make_directory(D)
    T=['T_%s_%s'%(a,b) for a in('Wood','MapBoard') for b in('BC','R','N')]; tools.import_asset_tasks([task(S+t+'.png',D) for t in T]); tx={t:unreal.load_asset(D+'/'+t) for t in T}
    for t,x in tx.items():
        if t.endswith('_N'): x.set_editor_property('srgb',False); x.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP); x.set_editor_property('flip_green_channel',True)
        elif t.endswith('_R'): x.set_editor_property('srgb',False); x.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS)
        else: x.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_BC7)
    mats={k:unreal.load_asset(G+'/Materials/'+k) for k in('M_Steel','M_ConcreteA')}
    for n,t,tint in(('M_Wood','T_Wood',(1,1,1)),('M_WoodDark','T_Wood',(.42,.38,.34)),('M_MapBoard','T_MapBoard',(1,1,1))):
        m=mat(n); bc=E(m,unreal.MaterialExpressionTextureSample,-900,-200,texture=tx[t+'_BC'],sampler_type=ST.SAMPLERTYPE_COLOR); r=E(m,unreal.MaterialExpressionTextureSample,-900,100,texture=tx[t+'_R'],sampler_type=ST.SAMPLERTYPE_MASKS); nn=E(m,unreal.MaterialExpressionTextureSample,-900,400,texture=tx[t+'_N'],sampler_type=ST.SAMPLERTYPE_NORMAL)
        c=E(m,unreal.MaterialExpressionConstant3Vector,-900,-400,constant=unreal.LinearColor(*tint,1)); mu=E(m,unreal.MaterialExpressionMultiply,-500,-200); L(n,mel.connect_material_expressions(bc,'RGB',mu,'A'),mel.connect_material_expressions(c,'',mu,'B')); sp=E(m,unreal.MaterialExpressionConstant,-500,250,r=.3)
        mel.connect_material_property(mu,'',P.MP_BASE_COLOR); mel.connect_material_property(r,'R',P.MP_ROUGHNESS); mel.connect_material_property(nn,'RGB',P.MP_NORMAL); mel.connect_material_property(sp,'',P.MP_SPECULAR); mel.recompile_material(m); mats[n]=m
    m=mat('M_Lamp'); e=E(m,unreal.MaterialExpressionConstant3Vector,-400,0,constant=unreal.LinearColor(9.,4.6,1.7,1)); b=E(m,unreal.MaterialExpressionConstant3Vector,-400,200,constant=unreal.LinearColor(.5,.32,.18,1)); mel.connect_material_property(e,'',P.MP_EMISSIVE_COLOR); mel.connect_material_property(b,'',P.MP_BASE_COLOR); mel.recompile_material(m); mats['M_Lamp']=m
    unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
    for n in('SM_Hut','SM_MapStone_0','SM_MapStone_1','SM_MapStone_2'):
        o=unreal.FbxImportUI(); o.set_editor_property('automated_import_should_detect_type',False); o.import_materials=False; o.import_textures=False; o.import_as_skeletal=False; o.import_mesh=True; o.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
        d=o.static_mesh_import_data; d.set_editor_property('combine_meshes',True); d.set_editor_property('auto_generate_collision',False); d.set_editor_property('generate_lightmap_u_vs',False); d.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        tools.import_asset_tasks([task(S+n+'.fbx',D,o)]); sm=unreal.load_asset(D+'/'+n); ns=sm.get_editor_property('nanite_settings'); ns.set_editor_property('enabled',False); sm.set_editor_property('nanite_settings',ns)
        if n=='SM_Hut':
            try: ns.set_editor_property('fallback_target',unreal.NaniteFallbackTarget.PERCENT_TRIANGLES); ns.set_editor_property('fallback_percent_triangles',1.0); sm.set_editor_property('nanite_settings',ns)
            except Exception as x: L('fallback',x)
            q=json.load(open(S+'hut_boxes.json'))['boxes']; unreal.MazeInstances.set_mesh_boxes(sm,[unreal.Box(unreal.Vector(a[0]*100,-c[1]*100,a[2]*100),unreal.Vector(c[0]*100,-a[1]*100,c[2]*100)) for a,c in q])
        for i,s in enumerate(sm.static_materials):
            k=str(s.imported_material_slot_name) if hasattr(s,'imported_material_slot_name') else str(s.material_slot_name); k=k if k in mats else str(s.material_slot_name); L(n,'slot',i,k); sm.set_material(i,mats[k])
        b=sm.get_bounds(); L(n,b.origin,b.box_extent)
    tools.import_asset_tasks([task(S+'SW_Stone_%d.wav'%k,G+'/Audio') for k in(1,2,3,4)])
    eal.save_directory(D,False,True); eal.save_directory(G+'/Audio',False,True)
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
unreal.SystemLibrary.quit_editor()
