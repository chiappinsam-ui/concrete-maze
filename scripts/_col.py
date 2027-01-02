
import bpy,numpy as np
O='C:/Users/Sam/Documents/ConcreteMaze/export/ue/'
for n in('SM_GrassPatch_0','SM_Ivy_0'):
    bpy.ops.import_scene.gltf(filepath=O+n+'.glb'); o=[q for q in bpy.context.selected_objects if q.type=='MESH'][0]; m=o.data
    c=m.color_attributes[0]; a=np.zeros(len(c.data)*4,'f'); c.data.foreach_get('color',a); a=a.reshape(-1,4); v=np.zeros(len(m.vertices)*3,'f'); m.vertices.foreach_get('co',v); v=v.reshape(-1,3)
    print('COL',n,c.name,c.domain,c.data_type,a.mean(0),np.percentile(a,5,axis=0),np.percentile(a,95,axis=0),v.min(0),v.max(0),len(m.polygons))
