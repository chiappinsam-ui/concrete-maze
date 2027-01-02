"""Brings the building pieces for the hammer into the game: models to /Game/Maze/Build, icons to /Game/Maze/Pack.
UnrealEditor-Cmd.exe ConcreteMaze.uproject -ExecutePythonScript=60_build_unreal.py  (run by "Build House Parts.bat")"""
import unreal,os,glob,traceback
B='C:/Users/Sam/Documents/ConcreteMaze/export/ue/build'; G='/Game/Maze/Build'; I='/Game/Maze/Pack'; TMP='/Game/Maze/BuildTmp'
eal=unreal.EditorAssetLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); say=lambda *a: unreal.log('HOUSE '+' '.join(str(x) for x in a))
def task(f,dst,o=None):
    t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False
    try: t.set_editor_property('async_',False)
    except Exception: pass
    if o: t.options=o
    return t
bad=0
try:
    pipe=unreal.InterchangeGenericAssetsPipeline(); q=pipe.get_editor_property('material_pipeline'); q.set_editor_property('import_materials',False); q.get_editor_property('texture_pipeline').set_editor_property('import_textures',False)
    m=pipe.get_editor_property('mesh_pipeline')
    for a in('collision','build_nanite','import_skeletal_meshes'):
        try: m.set_editor_property(a,False)
        except Exception as e: say('option',a,str(e)[:80])
    ov=unreal.InterchangePipelineStackOverride(); ov.add_pipeline(pipe); sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for f in sorted(glob.glob(B+'/glb/*.glb')):
        f=f.replace('\\','/'); n=os.path.basename(f)[:-4]; tmp=TMP+'/'+n; tools.import_asset_tasks([task(f,tmp,ov)]); s=[a for a in(unreal.load_asset(p.split('.')[0]) for p in eal.list_assets(tmp,True)) if isinstance(a,unreal.StaticMesh)]
        if len(s)!=1: bad+=1; say('PROBLEM',n,'gave',len(s),'meshes'); continue
        dst=G+'/'+n
        if eal.does_asset_exist(dst): eal.delete_asset(dst)
        if not eal.rename_asset(s[0].get_path_name().split('.')[0],dst): bad+=1; say('PROBLEM could not name',n); continue
        s=unreal.load_asset(dst); slots=[]
        for i,z in enumerate(s.get_editor_property('static_materials')):
            w=str(z.get_editor_property('material_slot_name')); k='Metal' if 'Metal' in w else 'Wood'; slots.append(w); s.set_material(i,unreal.load_asset(I+'/MP_SP_'+k))
        ns=s.get_editor_property('nanite_settings'); ns.set_editor_property('enabled',True); sub.set_nanite_settings(s,ns,True); sub.remove_collisions(s); eal.save_asset(dst,False); b=s.get_bounding_box()
        say(n,s.get_num_triangles(0),slots,[round(v) for v in(b.min.x,b.min.y,b.min.z)],[round(v) for v in(b.max.x,b.max.y,b.max.z)])
        if n=='SM_Build_Steps' and not b.min.y<-80: bad+=1; say('PROBLEM the outside is the wrong way round')
        if n=='SM_Build_Floor' and abs(b.max.x-150)>2: bad+=1; say('PROBLEM the scale is wrong')
    if eal.does_directory_exist(TMP): eal.delete_directory(TMP)
    mel=unreal.MaterialEditingLibrary; MP=unreal.MaterialProperty; n='M_Build_Ghost'   # the piece that isn't there yet: you can see through it
    if eal.does_asset_exist(G+'/'+n): g=unreal.load_asset(G+'/'+n); mel.delete_all_material_expressions(g)
    else: g=tools.create_asset(n,G,unreal.Material,unreal.MaterialFactoryNew())
    g.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT); g.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    c=mel.create_material_expression(g,unreal.MaterialExpressionConstant3Vector,-400,0); c.set_editor_property('constant',unreal.LinearColor(.30,.62,.80,1)); o=mel.create_material_expression(g,unreal.MaterialExpressionConstant,-400,250); o.set_editor_property('r',.26)
    if not(mel.connect_material_property(c,'',MP.MP_EMISSIVE_COLOR) and mel.connect_material_property(o,'',MP.MP_OPACITY)): bad+=1; say('PROBLEM the see-through material')
    mel.recompile_material(g); eal.save_loaded_asset(g,False)
    fs=sorted(glob.glob(B+'/icons/T_Pack_Build_*.png')); tools.import_asset_tasks([task(f.replace('\\','/'),I) for f in fs])
    for f in fs:
        x=unreal.load_asset(I+'/'+os.path.basename(f)[:-4])
        for k,v in(('srgb',True),('compression_settings',unreal.TextureCompressionSettings.TC_BC7),('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI),('mip_gen_settings',unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE),('filter',unreal.TextureFilter.TF_TRILINEAR),('never_stream',True),('address_x',unreal.TextureAddress.TA_CLAMP),('address_y',unreal.TextureAddress.TA_CLAMP)): x.set_editor_property(k,v)
        eal.save_loaded_asset(x,False)
    say('icons',len(fs)); say('DONE OK' if not bad else 'DONE WITH %d PROBLEMS'%bad)
except Exception: say('FAILED',traceback.format_exc())
unreal.SystemLibrary.quit_editor()
