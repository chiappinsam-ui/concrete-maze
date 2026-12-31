
import unreal,json,os,traceback
B='C:/Users/Sam/Documents/ConcreteMaze'; G='/Game/Maze/Characters'
L=lambda *a: unreal.log('CHARBUILD '+' '.join(str(x) for x in a))
eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; tools=unreal.AssetToolsHelpers.get_asset_tools()
def cmd(c): unreal.SystemLibrary.execute_console_command(None,c)
def task(f,dst,opt=None):
    t=unreal.AssetImportTask(); t.filename=f; t.destination_path=dst; t.automated=True; t.replace_existing=True; t.save=False
    if opt: t.options=opt
    return t
def ui(kind,sk=None):
    o=unreal.FbxImportUI(); o.set_editor_property('automated_import_should_detect_type',False); o.import_materials=False; o.import_textures=False; o.import_as_skeletal=True
    if kind=='mesh':
        o.mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH; o.import_mesh=True; o.import_animations=False; o.create_physics_asset=sk is None
        d=o.skeletal_mesh_import_data; d.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS); d.set_editor_property('import_morph_targets',False)
    else:
        o.mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION; o.import_mesh=False; o.import_animations=True; d=o.anim_sequence_import_data; d.set_editor_property('use_default_sample_rate',False); d.set_editor_property('custom_sample_rate',60)
        d.set_editor_property('animation_length',unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    if sk: o.skeleton=sk
    return o
def main():
    cmd('Interchange.FeatureFlags.Import.FBX 0')
    if not eal.does_directory_exist(G): eal.make_directory(G)
    mats={}
    def mat(name,d,tex=None):
        p=G+'/Materials/'+name; m=unreal.load_asset(p) if eal.does_asset_exist(p) else tools.create_asset(name,G+'/Materials',unreal.Material,unreal.MaterialFactoryNew()); mel.delete_all_material_expressions(m); P=unreal.MaterialProperty
        mel.set_material_usage(m,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
        if tex:
            t=mel.create_material_expression(m,unreal.MaterialExpressionTextureSample,-600,0); t.set_editor_property('texture',tex); tn=mel.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-600,-200); tn.set_editor_property('constant',unreal.LinearColor(.74,.60,.95,1) if 'Suit' in name else unreal.LinearColor(.92,.92,.92,1)); ml=mel.create_material_expression(m,unreal.MaterialExpressionMultiply,-300,0); mel.connect_material_expressions(t,'RGB',ml,'A'); mel.connect_material_expressions(tn,'',ml,'B'); mel.connect_material_property(ml,'',P.MP_BASE_COLOR)
            # dirtier, darker patches are rougher; clean cloth and skin keep a slight sheen
            c=mel.create_material_expression(m,unreal.MaterialExpressionCustom,-300,200); c.set_editor_property('code','float l=dot(T,float3(.3,.6,.1)); return saturate(R+(.30-l)*.5);'); c.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT1); a=[]
            for q in('T','R'): i=unreal.CustomInput(); i.set_editor_property('input_name',q); a.append(i)
            c.set_editor_property('inputs',a); r=mel.create_material_expression(m,unreal.MaterialExpressionConstant,-600,300); r.set_editor_property('r',d['rough']+.06); mel.connect_material_expressions(t,'RGB',c,'T'); mel.connect_material_expressions(r,'',c,'R'); mel.connect_material_property(c,'',P.MP_ROUGHNESS)
        else:
            c=mel.create_material_expression(m,unreal.MaterialExpressionConstant3Vector,-400,0); c.set_editor_property('constant',unreal.LinearColor(*d['color'],1)); mel.connect_material_property(c,'',P.MP_BASE_COLOR)
            for v,q,y in((d['rough'],P.MP_ROUGHNESS,200),(d['metal'],P.MP_METALLIC,300)): c=mel.create_material_expression(m,unreal.MaterialExpressionConstant,-400,y); c.set_editor_property('r',v); mel.connect_material_property(c,'',q)
        mel.recompile_material(m); return m
    for n in('male','female'):
        T=n.title(); D=G+'/'+T; W=B+'/characters/work/'; X=B+'/characters/export/'+n+'/'; info=json.load(open(W+n+'_rig.json'))['mats']; anims=json.load(open(W+n+'_anims.json'))
        tools.import_asset_tasks([task(W+'T_%s_%s.png'%(T,k),D) for k in('Suit','Skin')]); tx={k:unreal.load_asset(D+'/T_%s_%s'%(T,k)) for k in('Suit','Skin')}
        for t in tx.values(): t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_BC7); t.set_editor_property('lod_group',unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        for k,d in info.items():
            t=tx['Suit'] if k=='HZ_SuitYellow' else tx['Skin'] if k=='HZ_Skin' else None; key='M_'+k+('_'+T if t else '')
            if key not in mats: mats[key]=mat(key,d,t)
        tools.import_asset_tasks([task(X+'SK_Hazmat_%s.fbx'%T,D,ui('mesh'))]); sm=unreal.load_asset(D+'/SK_Hazmat_'+T); sk=sm.skeleton
        tools.import_asset_tasks([task(X+'SK_Hazmat_%s_FP.fbx'%T,D,ui('mesh',sk))]); fp=unreal.load_asset(D+'/SK_Hazmat_%s_FP'%T)
        for q in(sm,fp):
            ms=q.materials; out=[]
            for s in ms:
                k=str(s.get_editor_property('imported_material_slot_name')); key='M_'+k+('_'+T if k in('HZ_SuitYellow','HZ_Skin') else ''); s2=unreal.SkeletalMaterial(material_interface=mats[key],material_slot_name=k); out.append(s2)
            q.set_editor_property('materials',out)
        b=sm.get_bounds(); L(T,'bounds origin',b.origin,'extent',b.box_extent,'physics',sm.physics_asset,'same skeleton',fp.skeleton==sk,'slots',[str(s.material_slot_name) for s in sm.materials])
        ts=[task(X+'A_%s_%s.fbx'%(T,a),D+'/Anims',ui('anim',sk)) for a in anims]; tools.import_asset_tasks(ts); ok=0
        for a,i in anims.items():
            q=unreal.load_asset(D+'/Anims/A_%s_%s'%(T,a))
            if not q: L('MISSING',a,[x for x in eal.list_assets(D+'/Anims') if a in x]); continue
            ok+=1; q.set_editor_property('enable_root_motion',False)
            if a in('Jog_F','Idle','Land'): L(a,'length',q.get_play_length(),'expect',(i['frames']-1)/60.)
        L(T,'anims',ok,'of',len(anims))
        try:
            se=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem); L('lods',se.regenerate_lod(sm,3,False,False),se.regenerate_lod(fp,2,False,False),se.get_lod_count(sm))
        except Exception as e: L('lod',e)
    eal.save_directory(G,False,True); L('assets',len(eal.list_assets(G)))
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
unreal.SystemLibrary.quit_editor()
