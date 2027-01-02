"""Copies of the survival pack's materials without the second darkening, under the pack folder. Leaves /Game/SurvivalPack alone."""
import unreal,traceback
D='C:/Users/Sam/Documents/ConcreteMaze/_ui_test'; mel=unreal.MaterialEditingLibrary; eal=unreal.EditorAssetLibrary; out=[]
try:
    for n in('Bark','Wood','Metal','Cloth','Leather','Leaf','Skin','Earth','Smooth'):
        p='/Game/Maze/Pack/MP_SP_'+n
        if eal.does_asset_exist(p): eal.delete_asset(p)
        m=eal.duplicate_asset('/Game/SurvivalPack/Materials/M_SP_'+n,p); x=mel.get_material_property_input_node(m,unreal.MaterialProperty.MP_BASE_COLOR); k=0
        for e in mel.get_inputs_for_material_expression(m,x):
            if isinstance(e,unreal.MaterialExpressionPower): e.set_editor_property('const_exponent',1.0); k+=1
        mel.recompile_material(m); out.append('%s %d %s'%(n,k,eal.save_loaded_asset(m,False)))
    open(D+'/fixmat.txt','w').write('OK\n'+'\n'.join(out))
except Exception: open(D+'/fixmat.txt','w').write(traceback.format_exc())
unreal.SystemLibrary.quit_editor()
