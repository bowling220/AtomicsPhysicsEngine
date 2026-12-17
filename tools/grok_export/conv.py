import bpy, glob, os, numpy as np
for f in sorted(glob.glob('F:/GrokExport/out/*.fbx')):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=f)
    d = {}; n = 0; cards = []
    for o in bpy.data.objects:
        if o.type != 'MESH': continue
        me = o.data; me.calc_loop_triangles(); T = len(me.loop_triangles); lt = np.empty(T*3, int); me.loop_triangles.foreach_get('loops', lt); vt = np.empty(T*3, int); me.loop_triangles.foreach_get('vertices', vt); mi = np.empty(T, int); me.loop_triangles.foreach_get('material_index', mi)
        co = np.empty(len(me.vertices)*3); me.vertices.foreach_get('co', co); M = np.array(o.matrix_world); co = co.reshape(-1,3) @ M[:3,:3].T + M[:3,3]
        nn = np.empty(len(me.loops)*3); me.corner_normals.foreach_get('vector', nn); nn = nn.reshape(-1,3) @ np.linalg.inv(M[:3,:3]); nn /= np.maximum(np.linalg.norm(nn,axis=1,keepdims=True),1e-9)
        uv = np.empty(len(me.loops)*2); me.uv_layers[0].data.foreach_get('uv', uv); uv = uv.reshape(-1,2)
        lab = np.arange(len(co)); e = np.empty(len(me.edges)*2,int); me.edges.foreach_get('vertices', e); e = e.reshape(-1,2)
        # islands over welded positions
        _, w = np.unique(np.round(co,4), axis=0, return_inverse=True); w = w.ravel(); lab = np.arange(w.max()+1); e = w[e]
        while True:
            m = np.minimum(lab[e[:,0]], lab[e[:,1]]); old = lab.copy(); np.minimum.at(lab, e[:,0], m); np.minimum.at(lab, e[:,1], m); lab = lab[lab]
            if (lab == old).all(): break
        p = co[vt]; p = np.stack([p[:,0], p[:,2], -p[:,1]],1); q = nn[lt]; q = np.stack([q[:,0], q[:,2], -q[:,1]],1); u = uv[lt]; u[:,1] = 1-u[:,1]
        v = np.concatenate([p,q,u],1).astype('f4'); isl = lab[w[vt[::3]]]
        np.savez(f[:-4]+'.npz', v=v, mat=mi, isl=isl, names=[m.name for m in me.materials]); 
        for k in range(len(me.materials)):
            s = mi==k; print('##', os.path.basename(f), me.materials[k].name, 'tris', s.sum(), 'islands', len(np.unique(isl[s])), end=' ')
        b = p.min(0), p.max(0); print('\n## box', np.round(b,2).tolist())
