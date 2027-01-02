"""Runs the survival pack's own importer, then brings in the pack's three models and every icon. Scratch project only."""
import unreal,os,glob,traceback,json
D='C:/Users/Sam/Documents/ConcreteMaze/_ui_test'; G='/Game/Maze/Pack'; eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); MP=unreal.MaterialProperty; out=[]
def task(f,dst,o=None):
    t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False
    try: t.set_editor_property('async_',False)
    except Exception: pass
    if o: t.options=o
    return t
def pics(fs,ui=True):
    tools.import_asset_tasks([task(f.replace('\\','/'),G) for f in fs])
    for f in fs:
        x=unreal.load_asset(G+'/'+os.path.basename(f).rsplit('.',1)[0])
        if ui:
            for k,v in (('srgb',True),('compression_settings',unreal.TextureCompressionSettings.TC_BC7),('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI),('mip_gen_settings',unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE),('filter',unreal.TextureFilter.TF_TRILINEAR),('never_stream',True),('address_x',unreal.TextureAddress.TA_CLAMP),('address_y',unreal.TextureAddress.TA_CLAMP)): x.set_editor_property(k,v)
        eal.save_loaded_asset(x,False)
def own():
    labs=[D+'/labels/T_PackLabel_%s.png'%n for n in('water','beans','oats')]; pics(labs,False); M={}
    def mat(n,col=None,tex=None,ro=.5,me=0.,op=None):
        m=tools.create_asset('MP_'+n,G,unreal.Material,unreal.MaterialFactoryNew()); E=lambda c,y,**k:[(e:=mel.create_material_expression(m,c,-400,y)),[e.set_editor_property(a,b) for a,b in k.items()]][0]
        if tex: mel.connect_material_property(E(unreal.MaterialExpressionTextureSample,0,texture=unreal.load_asset(G+'/T_PackLabel_'+tex)),'RGB',MP.MP_BASE_COLOR)
        else: mel.connect_material_property(E(unreal.MaterialExpressionConstant3Vector,0,constant=unreal.LinearColor(*col,1)),'',MP.MP_BASE_COLOR)
        mel.connect_material_property(E(unreal.MaterialExpressionConstant,250,r=ro),'',MP.MP_ROUGHNESS); mel.connect_material_property(E(unreal.MaterialExpressionConstant,350,r=me),'',MP.MP_METALLIC)
        if op: m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property('translucency_lighting_mode',unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING); mel.connect_material_property(E(unreal.MaterialExpressionConstant,450,r=op),'',MP.MP_OPACITY)
        mel.recompile_material(m); M['MP_'+n]=m; eal.save_loaded_asset(m,False)
    mat('Pet',(.30,.46,.52),ro=.10); mat('Cap',(.030,.13,.19),ro=.38); mat('Tin',(.60,.58,.55),ro=.28,me=1.)
    for n in('water','beans'): mat('Label_'+n,tex=n,ro=.5)
    mat('Label_oats',tex='oats',ro=.28,me=.3)
    pipe=unreal.InterchangeGenericAssetsPipeline(); q=pipe.get_editor_property('material_pipeline'); q.set_editor_property('import_materials',False); q.get_editor_property('texture_pipeline').set_editor_property('import_textures',False); pipe.get_editor_property('mesh_pipeline').set_editor_property('collision',False); ov=unreal.InterchangePipelineStackOverride(); ov.add_pipeline(pipe); sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for n in('water','beans','oats'):
        tools.import_asset_tasks([task(D+'/own/SM_Pack_%s.glb'%n,'/Game/OwnTmp/'+n,ov)]); s=[a for a in(unreal.load_asset(p.split('.')[0]) for p in eal.list_assets('/Game/OwnTmp/'+n,True)) if isinstance(a,unreal.StaticMesh)][0]; dst=G+'/SM_Pack_'+n; eal.rename_asset(s.get_path_name().split('.')[0],dst); s=unreal.load_asset(dst)
        for i,z in enumerate(s.get_editor_property('static_materials')): s.set_material(i,M[str(z.get_editor_property('material_slot_name'))])
        sub.remove_collisions(s); sub.set_convex_decomposition_collisions(s,1,16,100000); eal.save_loaded_asset(s,False); b=s.get_bounding_box(); out.append('%s %s'%(n,[round(b.max.x-b.min.x,1),round(b.max.y-b.min.y,1),round(b.max.z-b.min.z,1)]))
try:
    if os.environ.get('SP_WHAT')=='icons': pics(sorted(glob.glob(D+'/icons/T_Pack_*.png'))); out.append('icons %d'%len(glob.glob(D+'/icons/T_Pack_*.png')))
    else: own()
    open(D+'/imp_%s.txt'%os.environ.get('SP_WHAT','own'),'w').write('OK\n'+'\n'.join(out))
except Exception: open(D+'/imp_%s.txt'%os.environ.get('SP_WHAT','own'),'w').write(traceback.format_exc())
unreal.SystemLibrary.quit_editor()
