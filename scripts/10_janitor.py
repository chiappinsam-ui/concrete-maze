import unreal,json,os,traceback,glob
B='C:/Users/Sam/Documents/ConcreteMaze'; G='/Game/Maze/Janitor'; J=B+'/janitor/'
L=lambda *a: unreal.log('JANBUILD '+' '.join(str(x) for x in a))
eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools(); P=unreal.MaterialProperty
def task(f,dst,opt=None):
    t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False
    if opt: t.options=opt
    return t
def ui(kind,sk=None):
    o=unreal.FbxImportUI(); o.set_editor_property('automated_import_should_detect_type',False); o.import_materials=False; o.import_textures=False; o.import_as_skeletal=True
    if kind=='mesh':
        o.mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH; o.import_mesh=True; o.import_animations=False; o.create_physics_asset=False
        d=o.skeletal_mesh_import_data; d.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS); d.set_editor_property('import_morph_targets',False)
    else:
        o.mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION; o.import_mesh=False; o.import_animations=True; d=o.anim_sequence_import_data; d.set_editor_property('use_default_sample_rate',False); d.set_editor_property('custom_sample_rate',60); d.set_editor_property('animation_length',unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    if sk: o.skeleton=sk
    return o
def main():
    unreal.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
    if not eal.does_directory_exist(G): eal.make_directory(G)
    T=['T_Janitor_%s_%s'%(a,b) for a in('Flesh','Gear') for b in('D','N','ORM')]; tools.import_asset_tasks([task(J+t+'.png',G) for t in T]); tx={t:unreal.load_asset(G+'/'+t) for t in T}
    for t,x in tx.items():
        x.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        if t.endswith('_N'): x.set_editor_property('srgb',False); x.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP); x.set_editor_property('flip_green_channel',True)
        elif t.endswith('_ORM'): x.set_editor_property('srgb',False); x.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS)
        else: x.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_BC7)
        L(t,x.blueprint_get_size_x())
    mats={}
    for k in('Flesh','Gear'):
        n='M_Janitor_'+k; p=G+'/'+n; m=unreal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset(n,G,unreal.Material,unreal.MaterialFactoryNew()); mel.delete_all_material_expressions(m); mel.set_material_usage(m,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
        def tex(s,y,st):
            e=mel.create_material_expression(m,unreal.MaterialExpressionTextureSample,-600,y); e.set_editor_property('texture',tx['T_Janitor_%s_%s'%(k,s)]); e.set_editor_property('sampler_type',st); return e
        d=tex('D',0,unreal.MaterialSamplerType.SAMPLERTYPE_COLOR); q=tex('N',300,unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL); o=tex('ORM',600,unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        mel.connect_material_property(d,'RGB',P.MP_BASE_COLOR); mel.connect_material_property(q,'RGB',P.MP_NORMAL)
        for c,pr in(('R',P.MP_AMBIENT_OCCLUSION),('G',P.MP_ROUGHNESS),('B',P.MP_METALLIC)): mel.connect_material_property(o,c,pr)
        mel.recompile_material(m); mats[n]=m
    tools.import_asset_tasks([task(J+'export/SK_Janitor.fbx',G,ui('mesh'))]); sm=unreal.load_asset(G+'/SK_Janitor'); sk=sm.skeleton; out=[]
    for s in sm.materials: k=str(s.get_editor_property('imported_material_slot_name')); out.append(unreal.SkeletalMaterial(material_interface=mats.get(k) or mats['M_Janitor_Flesh' if 'Flesh' in k else 'M_Janitor_Gear'],material_slot_name=k)); L('slot',k)
    sm.set_editor_property('materials',out); b=sm.get_bounds(); L('bounds',b.origin,b.box_extent)
    tools.import_asset_tasks([task(J+'export/A_Jan_%s.fbx'%a,G,ui('anim',sk)) for a in json.load(open(J+'anims.json'))])
    for a,i in json.load(open(J+'anims.json')).items():
        q=unreal.load_asset(G+'/A_Jan_'+a)
        if not q: L('MISSING',a); continue
        q.set_editor_property('enable_root_motion',False); L(a,q.get_play_length(),'expect',i['len'])
    se=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem); L('lods',se.regenerate_lod(sm,4,False,False),se.get_lod_count(sm))
    fs=sorted(glob.glob(B+'/audio/final/SW_Jan_*.wav')+glob.glob(B+'/audio/final/SW_Heart_*.wav')); tools.import_asset_tasks([task(f,'/Game/Maze/Audio') for f in fs])
    for f in fs:
        w=unreal.load_asset('/Game/Maze/Audio/'+os.path.basename(f)[:-4])
        if 'Loop' in f: w.set_editor_property('looping',True)
    L('sounds',len(fs)); eal.save_directory(G,False,True); eal.save_directory('/Game/Maze/Audio',False,True)
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
unreal.SystemLibrary.quit_editor()
