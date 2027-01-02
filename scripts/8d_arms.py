# Male only: new forearms, wrists and shoulder joints, with his animations re-imported to match the moved joints.

import unreal,json,os,traceback
B='C:/Users/Sam/Documents/ConcreteMaze'; G='/Game/Maze/Characters'
L=lambda *a: unreal.log('ARMBUILD '+' '.join(str(x) for x in a))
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
        d=o.skeletal_mesh_import_data; d.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS); d.set_editor_property('import_morph_targets',False); d.set_editor_property('update_skeleton_reference_pose',True)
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
    only=['male']
    for n in only:
        T=n.title(); D=G+'/'+T; X=B+'/characters/export/'+n+'/'; info=json.load(open(B+'/characters/work/'+n+'_rig.json'))['mats']
        def pick(k):
            key='M_'+k+('_'+T if k in('HZ_SuitYellow','HZ_Skin') else ''); p=G+'/Materials/'+key
            if key not in mats: mats[key]=unreal.load_asset(p) if eal.does_asset_exist(p) else mat(key,info[k])
            return mats[key]
        old=unreal.load_asset(D+'/SK_Hazmat_'+T); sk=old.skeleton; pa=old.physics_asset; b0=old.get_bounds(); L(T,'before',b0.box_extent,'slots',len(old.materials),'physics',pa)
        done=[]
        for k in('','_FP'):
            nm='SK_Hazmat_%s%s'%(T,k); tools.import_asset_tasks([task(X+nm+'.fbx',D,ui('mesh',sk))]); q=unreal.load_asset(D+'/'+nm); out=[]
            for s in q.materials:
                n2=str(s.get_editor_property('imported_material_slot_name')); out.append(unreal.SkeletalMaterial(material_interface=pick(n2),material_slot_name=n2))
            q.set_editor_property('materials',out); assert q.skeleton==sk,'skeleton changed'
            if not k and q.physics_asset!=pa: q.set_editor_property('physics_asset',pa)
            se=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem); r=se.regenerate_lod(q,2 if k else 3,False,False); done.append(q)
            L(nm,'verts',se.get_num_verts(q,0),'lods',se.get_lod_count(q),r,'physics',q.physics_asset,'extent',q.get_bounds().box_extent,'slots',[str(s.material_slot_name) for s in q.materials])
        for q in done: L('saved',q.get_name(),eal.save_loaded_asset(q,False))
        anims=json.load(open(B+'/characters/work/'+n+'_anims.json')); AL=unreal.AnimationLibrary
        def arm(): 
            q=unreal.load_asset(D+'/Anims/A_%s_Idle'%T); return [round(AL.get_bone_pose_for_time(q,b,0.0,False).translation.length(),2) for b in('clavicle_r','upperarm_r','lowerarm_r','hand_r')]
        L('joint lengths before',arm()); tools.import_asset_tasks([task(X+'A_%s_%s.fbx'%(T,a),D+'/Anims',ui('anim',sk)) for a in anims]); ok=0
        for a,i in anims.items():
            q=unreal.load_asset(D+'/Anims/A_%s_%s'%(T,a)); q.set_editor_property('enable_root_motion',False); assert abs(q.get_play_length()-(i['frames']-1)/60.)<.02,(a,q.get_play_length(),i['frames']); ok+=bool(eal.save_loaded_asset(q,False))
        L('joint lengths after',arm()); L('anims saved',ok,'of',len(anims))
        L('saved skeleton',eal.save_loaded_asset(sk,False))
    for k,m in mats.items():
        if k.startswith(('M_OX_','M_GM_Hose')): L('saved',k,eal.save_loaded_asset(m,False))
try: main(); L('DONE OK')
except Exception: L('FAILED',traceback.format_exc().replace('\n',' | '))
unreal.SystemLibrary.quit_editor()
