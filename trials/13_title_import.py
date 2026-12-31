"""Imports T_TitlePaint.png over the door paint. -ExecutePythonScript"""
import unreal,os,traceback
H=os.path.dirname(os.path.abspath(__file__)).replace('\\','/'); D='/Game/Maze/Textures'
try:
    t=unreal.AssetImportTask(); t.filename=H+'/T_TitlePaint.png'; t.destination_path=D; t.automated=True; t.replace_existing=True; t.save=False; unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t]); x=unreal.load_asset(D+'/T_TitlePaint')
    x.set_editor_property('srgb',False); x.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS); x.set_editor_property('address_x',unreal.TextureAddress.TA_CLAMP); x.set_editor_property('address_y',unreal.TextureAddress.TA_CLAMP)
    unreal.EditorAssetLibrary.save_asset(D+'/T_TitlePaint',False); unreal.log('TITLE DONE OK %d x %d'%(x.blueprint_get_size_x(),x.blueprint_get_size_y()))
except Exception: unreal.log('TITLE FAILED '+traceback.format_exc().replace('\n',' | '))
unreal.SystemLibrary.quit_editor()
