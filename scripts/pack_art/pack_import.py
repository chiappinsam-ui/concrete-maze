"""Brings the pack screen's pictures into /Game/Maze/Pack. -ExecutePythonScript"""
import unreal,os,traceback
H=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); D='/Game/Maze/Pack'
try:
    n=[f[:-4] for f in sorted(os.listdir(H)) if f.startswith('T_Pack') and f.endswith('.png')]; ts=[]
    for f in n: t=unreal.AssetImportTask(); t.filename=H+'/'+f+'.png'; t.destination_path=D; t.automated=True; t.replace_existing=True; t.save=False; ts.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(ts); out=[]
    for f in n:
        x=unreal.load_asset(D+'/'+f)
        for k,v in (('srgb',True),('compression_settings',unreal.TextureCompressionSettings.TC_BC7),('lod_group',unreal.TextureGroup.TEXTUREGROUP_UI),('mip_gen_settings',unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE),('filter',unreal.TextureFilter.TF_TRILINEAR),('never_stream',True),('address_x',unreal.TextureAddress.TA_CLAMP),('address_y',unreal.TextureAddress.TA_CLAMP)): x.set_editor_property(k,v)
        out.append('%s %dx%d %s'%(f,x.blueprint_get_size_x(),x.blueprint_get_size_y(),unreal.EditorAssetLibrary.save_asset(D+'/'+f,False)))
    open(H+'/import.txt','w').write('OK\n'+'\n'.join(out))
except Exception: open(H+'/import.txt','w').write(traceback.format_exc())
