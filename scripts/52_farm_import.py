"""Seed packets, wheat, bread, stew and their pictures into /Game/Maze/Pack of a scratch project; the files are copied over afterwards."""
import unreal,glob,os,traceback
F='C:/Users/Sam/Documents/ConcreteMaze/export/farm/'; G='/Game/Maze/Pack'; eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); MP=unreal.MaterialProperty; out=[]
def task(f,dst,o=None):
    t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False
    try: t.set_editor_property('async_',False)
    except Exception: pass
    if o: t.options=o
    return t
try:
    N=('Wheat','Carrot','Cabbage','Tomato','Pumpkin','Corn'); pics=sorted(glob.glob(F+'icons/T_Pack_*.png')); tools.import_asset_tasks([task(f.replace('\\\\','/').replace(chr(92),'/'),G) for f in pics]+[task(F+'T_Seeds_%s.png'%n,G) for n in N])
    for f in pics:
        x=unreal.load_asset(G+'/'+os.path.basename(f)[:-4])
        for k,v in (('srgb',True),('compression_settings',unreal.TextureCompressionSettings.TC_BC7),('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI),('mip_gen_settings',unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE),('filter',unreal.TextureFilter.TF_TRILINEAR),('never_stream',True),('address_x',unreal.TextureAddress.TA_CLAMP),('address_y',unreal.TextureAddress.TA_CLAMP)): x.set_editor_property(k,v)
        eal.save_loaded_asset(x,False)
    M={}
    def mat(n,tex=None,ro=.8):
        m=tools.create_asset('MP_'+n,G,unreal.Material,unreal.MaterialFactoryNew())
        if tex: e=mel.create_material_expression(m,unreal.MaterialExpressionTextureSample,-400,0); e.set_editor_property('texture',unreal.load_asset(G+'/'+tex)); eal.save_loaded_asset(unreal.load_asset(G+'/'+tex),False)
        else: e=mel.create_material_expression(m,unreal.MaterialExpressionVertexColor,-400,0)
        if not tex:
            p=mel.create_material_expression(m,unreal.MaterialExpressionPower,-200,0); p.set_editor_property('const_exponent',2.0); mel.connect_material_expressions(e,'',p,'Base'); e=p
        mel.connect_material_property(e,'RGB' if tex else '',MP.MP_BASE_COLOR); r=mel.create_material_expression(m,unreal.MaterialExpressionConstant,-400,300); r.set_editor_property('r',ro); mel.connect_material_property(r,'',MP.MP_ROUGHNESS); s=mel.create_material_expression(m,unreal.MaterialExpressionConstant,-400,400); s.set_editor_property('r',.3); mel.connect_material_property(s,'',MP.MP_SPECULAR)
        mel.recompile_material(m); eal.save_loaded_asset(m,False); return m
    fm=mat('Farm'); M={'Seeds_'+n:mat('Seeds_'+n,'T_Seeds_'+n) for n in N}
    pipe=unreal.InterchangeGenericAssetsPipeline(); q=pipe.get_editor_property('material_pipeline'); q.set_editor_property('import_materials',False); q.get_editor_property('texture_pipeline').set_editor_property('import_textures',False); pipe.get_editor_property('mesh_pipeline').set_editor_property('collision',False)
    try: pipe.get_editor_property('common_meshes_properties').set_editor_property('vertex_color_import_option',unreal.InterchangeVertexColorImportOption.IVCIO_REPLACE)
    except Exception as e: out.append('vc '+str(e))
    ov=unreal.InterchangePipelineStackOverride(); ov.add_pipeline(pipe)
    for f in sorted(glob.glob(F+'SM_*.glb')):
        n=os.path.basename(f)[3:-4]; tools.import_asset_tasks([task(f.replace(chr(92),'/'),'/Game/Tmp/'+n,ov)]); s=[a for a in(unreal.load_asset(p.split('.')[0]) for p in eal.list_assets('/Game/Tmp/'+n,True)) if isinstance(a,unreal.StaticMesh)][0]; dst=G+'/SM_'+n; eal.rename_asset(s.get_path_name().split('.')[0],dst); s=unreal.load_asset(dst)
        for i in range(len(s.get_editor_property('static_materials'))): s.set_material(i,M.get(n,fm))
        ns=s.get_editor_property('nanite_settings'); ns.set_editor_property('enabled',False); s.set_editor_property('nanite_settings',ns); b=s.get_bounding_box(); eal.save_loaded_asset(s,False); out.append('%s %s'%(n,[round(b.max.x-b.min.x,1),round(b.max.y-b.min.y,1),round(b.max.z-b.min.z,1),round(b.min.z,2)]))
    open(F+'import.txt','w').write('OK\n'+'\n'.join(out))
except Exception: open(F+'import.txt','w').write(traceback.format_exc())
unreal.SystemLibrary.quit_editor()
