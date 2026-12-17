import bpy, bmesh, numpy as np
W = {'SM_PH_fir_tree_01_a':(['M_GrokBark_1'],650),'SM_PH_fir_tree_01_b':(['M_GrokBark_1'],650),'SM_PH_fir_tree_01_c':(['M_GrokBark_3'],650),'SM_PH_tree_small_02':(['M_GrokBark'],700),
 'SM_PH_fir_sapling_medium_a':(['MI_firsaplingmediumbranches'],99999),'SM_PH_fir_sapling_medium_c':(['MI_firsaplingmediumbranches'],99999),'SM_PH_dead_tree_trunk_02':(['M_GrokBark'],1100),'SM_PH_tree_stump_01':(['M_GrokBark'],900)}
for n,(mats,want) in W.items():
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath='F:/GrokExport/out/'+n+'.fbx')
    o=[o for o in bpy.data.objects if o.type=='MESH'][0]; me=o.data; keep=[i for i,m in enumerate(me.materials) if m.name in mats]
    b=bmesh.new(); b.from_mesh(me); bmesh.ops.delete(b, geom=[f for f in b.faces if f.material_index not in keep], context='FACES'); bmesh.ops.remove_doubles(b, verts=b.verts, dist=1e-4); b.to_mesh(me); b.free()
    for lod,w in ((0,want),(1,900 if want==99999 else max(90,want//6))):
        for m in list(o.modifiers): o.modifiers.remove(m)
        m=o.modifiers.new('d','DECIMATE'); m.ratio=min(1.0,w/max(1,len(me.polygons))); dg=bpy.context.evaluated_depsgraph_get(); e=o.evaluated_get(dg); x=e.to_mesh(); x.calc_loop_triangles()
        T=len(x.loop_triangles); lt=np.empty(T*3,int); x.loop_triangles.foreach_get('loops',lt); vt=np.empty(T*3,int); x.loop_triangles.foreach_get('vertices',vt)
        M=np.array(o.matrix_world); co=np.empty(len(x.vertices)*3); x.vertices.foreach_get('co',co); co=co.reshape(-1,3)@M[:3,:3].T+M[:3,3]; vn=np.empty(len(x.vertices)*3); x.vertices.foreach_get('normal',vn); vn=vn.reshape(-1,3)@np.linalg.inv(M[:3,:3]); vn/=np.maximum(np.linalg.norm(vn,axis=1,keepdims=True),1e-9)
        uv=np.empty(len(x.loops)*2); x.uv_layers[0].data.foreach_get('uv',uv); uv=uv.reshape(-1,2)[lt]; uv[:,1]=1-uv[:,1]; p=co[vt]; q=vn[vt]
        np.savez('F:/GrokExport/out/%s_trunk%d.npz'%(n,lod), v=np.concatenate([p[:,[0]],p[:,[2]],-p[:,[1]],q[:,[0]],q[:,[2]],-q[:,[1]],uv],1).astype('f4')); print('##',n,lod,T)
