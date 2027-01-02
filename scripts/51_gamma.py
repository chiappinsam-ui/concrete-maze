import bpy
for m in bpy.data.materials:
    if not m.use_nodes or 'Principled BSDF' not in m.node_tree.nodes or m.node_tree.nodes.get('Gam'): continue
    t=m.node_tree; i=t.nodes['Principled BSDF'].inputs['Base Color']
    if not i.links: continue
    s=i.links[0].from_socket; g=t.nodes.new('ShaderNodeGamma'); g.name='Gam'; g.inputs[1].default_value=1.9 if m.name=='M_Farm' else 1.65; t.links.new(s,g.inputs[0]); t.links.new(g.outputs[0],i)
bpy.ops.wm.save_mainfile()
