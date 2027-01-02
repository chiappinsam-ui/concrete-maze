# Wall tops that lie flush with the floor get floor texture, boulders get properly mapped texture.
import bpy,json,os
O='C:/Users/Sam/Documents/ConcreteMaze/export/ue/'; D=O+'big/'; J=D+'meshes_big.json'; I=json.load(open(J)); W=json.load(open(O+'meshes.json')); BL=json.load(open(O+'boulders.json'))
def mat(n): return bpy.data.materials.get(n) or bpy.data.materials.new(n)
for n in('SM_ShiftWall_00','SM_ShiftWall_01','SM_Boulder_0','SM_Boulder_1','SM_Boulder_2'):
    bpy.ops.object.select_all(action='DESELECT'); bpy.ops.import_scene.gltf(filepath=O+n+'.glb'); o=next(q for q in bpy.context.selected_objects if q.type=='MESH'); bpy.context.view_layer.objects.active=o; bpy.ops.object.transform_apply(location=True,rotation=True,scale=True); m=o.data
    for i,k in enumerate(W[n]['mats']):
        if i<len(m.materials): m.materials[i]=mat(k)
        else: m.materials.append(mat(k))
    u=m.uv_layers[0].data; top=max(v.co.z for v in m.vertices); k=0; gi=W[n]['mats'].index('M_Ground') if 'M_Ground' in W[n]['mats'] else -1
    for p in m.polygons:
        nr=p.normal
        if 'Shift' in n:
            if nr.z<.55 or p.center.z<top-1.2: continue
            p.material_index=gi; k+=1
            for li in p.loop_indices: c=m.vertices[m.loops[li].vertex_index].co; u[li].uv=(c.x/12+.31,c.y/12+.47)
        else:
            a=max(range(3),key=lambda q:abs(nr[q])); k+=1
            for li in p.loop_indices: c=m.vertices[m.loops[li].vertex_index].co; u[li].uv=((c.y if a==0 else c.x)/9+.2*a,(c.y if a==2 else c.z)/9+.13)
    nn=n.replace('SM_ShiftWall','SM_RiseWall').replace('SM_Boulder','SM_Crag'); o.name=nn; m.name=nn
    for q in list(bpy.context.selected_objects):
        if q!=o: q.select_set(False)
    o.select_set(True); bpy.ops.export_scene.gltf(filepath=D+nn+'.glb',export_format='GLB',use_selection=True,export_materials='EXPORT',export_animations=False)
    mn=[min(v.co[i] for v in m.vertices) for i in range(3)]; mx=[max(v.co[i] for v in m.vertices) for i in range(3)]
    I[nn]=dict(min=mn,max=mx,mats=W[n]['mats'],polys=len(m.polygons),boxes=[[[mn[0],mn[1],mn[2]],[mx[0],mx[1],mx[2]]]] if 'Shift' in n else [[[a[0],a[1],0],[b[0],b[1],b[2]]] for a,b in BL[n]]); print('FIX',nn,k,len(m.polygons))
json.dump(I,open(J,'w'),indent=1)
