"""Imports T_TitlePaint.png and rebuilds the door paint material: bright letters on a dark panel, with a faint glow for night. -ExecutePythonScript"""
import unreal,os,shutil,traceback
H=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); D='/Game/Maze/Textures'; M='/Game/Maze/Materials'
GLOW=.14		# 0 = plain paint. Higher is easier to see at night
try:
    eal=unreal.EditorAssetLibrary; mel=unreal.MaterialEditingLibrary; MP=unreal.MaterialProperty; OT=unreal.CustomMaterialOutputType; link=mel.connect_material_expressions
    # keep the old title, once
    C=unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()).rstrip('/')+'/Maze'; BK=os.path.dirname(H)+'/scripts/backup_before_bold_title'; os.makedirs(BK,exist_ok=True)
    for q in('Textures/T_TitlePaint','Materials/M_TitlePaint','Materials/MI_TitlePaint_0','Materials/MI_TitlePaint_1'):
        o=BK+'/'+q.split('/')[1]+'.uasset'
        if not os.path.exists(o): shutil.copy2(C+'/'+q+'.uasset',o)
    m=unreal.load_asset(M+'/M_TitlePaint')
    if not m: raise RuntimeError('M_TitlePaint is missing')
    t=unreal.AssetImportTask(); t.filename=H+'/T_TitlePaint.png'; t.destination_path=D; t.automated=True; t.replace_existing=True; t.save=False; unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    x=unreal.load_asset(D+'/T_TitlePaint'); x.set_editor_property('srgb',False); x.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS); x.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP); x.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
    mel.delete_all_material_expressions(m); E=lambda c,a,b: mel.create_material_expression(m,c,a,b)
    def cust(code,inp,out,a,b):
        c=E(unreal.MaterialExpressionCustom,a,b); c.set_editor_property('code',code); c.set_editor_property('output_type',out); q=[]
        for i in inp: k=unreal.CustomInput(); k.set_editor_property('input_name',i); q.append(k)
        c.set_editor_property('inputs',q); return c
    uv=E(unreal.MaterialExpressionTextureCoordinate,-1100,0); half=E(unreal.MaterialExpressionScalarParameter,-1100,150); half.set_editor_property('parameter_name','Half')
    c=cust('return float2(UV.y*0.5+H*0.5,1-UV.x);',['UV','H'],OT.CMOT_FLOAT2,-900,0); link(uv,'',c,'UV'); link(half,'',c,'H')
    s=E(unreal.MaterialExpressionTextureSample,-650,0); s.set_editor_property('texture',x); s.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_MASKS); link(c,'',s,'UVs')
    col=cust('return lerp(float3(0.012,0.012,0.013),float3(0.90,0.20,0.03),A);',['A'],OT.CMOT_FLOAT3,-300,-150); link(s,'R',col,'A')
    glow=cust('return float3(0.90,0.20,0.03)*A*%.3f;'%GLOW,['A'],OT.CMOT_FLOAT3,-300,50); link(s,'R',glow,'A')
    op=cust('return saturate(max(A*0.98,P*0.88));',['A','P'],OT.CMOT_FLOAT1,-300,250); link(s,'R',op,'A'); link(s,'G',op,'P')
    r=E(unreal.MaterialExpressionConstant,-300,400); r.set_editor_property('r',.68)
    for e,p in((col,MP.MP_BASE_COLOR),(glow,MP.MP_EMISSIVE_COLOR),(op,MP.MP_OPACITY),(r,MP.MP_ROUGHNESS)):
        if not mel.connect_material_property(e,'',p): raise RuntimeError('could not connect %s'%p)
    mel.recompile_material(m)
    for i in(0,1): mel.update_material_instance(unreal.load_asset(M+'/MI_TitlePaint_%d'%i))
    ok=[eal.save_asset(p,False) for p in(D+'/T_TitlePaint',M+'/M_TitlePaint',M+'/MI_TitlePaint_0',M+'/MI_TitlePaint_1')]
    if not all(ok): raise RuntimeError('could not save %s'%ok)
    open(H+'/title_result.txt','w').write('TITLE DONE OK')
    unreal.log('TITLE DONE OK %d x %d'%(x.blueprint_get_size_x(),x.blueprint_get_size_y()))
except Exception:
    unreal.log_error('TITLE FAILED '+traceback.format_exc().replace('\n',' | ')); open(H+'/title_result.txt','w').write(traceback.format_exc())
if 'ExecutePythonScript' in unreal.SystemLibrary.get_command_line(): unreal.SystemLibrary.quit_editor()		# never closes an editor somebody is working in
