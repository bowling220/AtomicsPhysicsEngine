# Turns a heavy textured .glb (Meshy) into a light prop that keeps its own shape and its own picture: bucket, cup, stick, crate.
# bake_prop.py makes round closed things and flat ones; this one also does hollow things.
#   blender -b --factory-startup -P bake_mesh.py -- in.glb out.prop triangles [texture size] [hollow|long|box]
# hollow: faces that look into it get 2 added to u, so the shader can tell inside from outside. box: its long side goes along z.
# The file is the same as bake_prop.py writes: header, vertices (x, y, z, u, nx, ny, nz, v), RGBA8 pictures. A: metal.
import bpy, sys, struct, numpy as np
a = sys.argv[sys.argv.index("--") + 1:]; src, out, want = a[0], a[1], int(a[2]); T = int(a[3]) if len(a) > 3 else 1024; kind = a[4] if len(a) > 4 else ""
bpy.ops.object.select_all(action="SELECT"); bpy.ops.object.delete(); bpy.ops.import_scene.gltf(filepath=src)
ob = [o for o in bpy.context.scene.objects if o.type == "MESH"][0]; bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); bpy.context.view_layer.objects.active = ob
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True); me = ob.data
if me.has_custom_normals: bpy.ops.mesh.customdata_custom_splitnormals_clear()
size = max(ob.dimensions); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=size * 1e-6); bpy.ops.object.mode_set(mode="OBJECT")
m = ob.modifiers.new("d", "DECIMATE"); m.ratio = min(1.0, want / len(me.polygons)); m.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier="d"); bpy.ops.object.shade_smooth_by_angle(angle=0.7)
me = ob.data; me.calc_loop_triangles(); n = len(me.loop_triangles); get = lambda c, p, k, t=np.float32: (lambda v: (c.foreach_get(p, v), v)[1])(np.empty(len(c) * k, t))
co = get(me.vertices, "co", 3).reshape(-1, 3); tv = get(me.loop_triangles, "vertices", 3, np.int32); tl = get(me.loop_triangles, "loops", 3, np.int32); uv = get(me.uv_layers[0].data, "uv", 2).reshape(-1, 2); nr = get(me.corner_normals, "vector", 3).reshape(-1, 3)
turn = (lambda v: v[:, [1, 2, 0]]) if kind == "box" else (lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1))
co, nr = turn(co), turn(nr); mid = (co.max(0) + co.min(0)) / 2; half = (co.max(0) - co.min(0)) / 2; P = ((co - mid) / half)[tv]; N = nr[tl]; UV = uv[tl] % 1.0; UV[:, 1] = 1 - UV[:, 1]
if kind == "hollow":
    p = P.reshape(-1, 3, 3); q = p.mean(1); f = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]); f *= np.sign((f * N.reshape(-1, 3, 3).sum(1)).sum(1))[:, None]; f /= np.maximum(np.linalg.norm(f, axis=1, keepdims=True), 1e-9); r = np.hypot(q[:, 0], q[:, 2])
    inside = ((f[:, 0] * q[:, 0] + f[:, 2] * q[:, 2]) / np.maximum(r, 1e-6) < -.3) & (q[:, 1] < .97) | (f[:, 1] > .5) & (r < .84) & (q[:, 1] < 0); UV[:, 0] += np.repeat(inside, 3) * 2.0; print("inside", inside.mean())
if kind == "box":       # nobody models the underside: it gets the lid's planks
    c = P.reshape(-1, 3, 3).mean(1)[:, 1]; keep = np.repeat(c > -.90, 3); lid = np.repeat(c > .90, 3); f = np.array([1, -1, 1], np.float32); t = lambda v: v[lid].reshape(-1, 3, v.shape[1])[:, ::-1].reshape(-1, v.shape[1])
    P, N, UV = np.concatenate([P[keep], t(P) * f]), np.concatenate([N[keep], t(N) * f]), np.concatenate([UV[keep], t(UV)]); print("underside from", lid.sum() // 3, "triangles")
bsdf = next(x for x in me.materials[0].node_tree.nodes if x.type == "BSDF_PRINCIPLED")
def image(sock):
    if not sock.links: return None
    nd = sock.links[0].from_node
    while nd.type != "TEX_IMAGE": nd = nd.inputs[0].links[0].from_node
    w, h = nd.image.size; px = np.empty(w * h * 4, np.float32); nd.image.pixels.foreach_get(px); px = px.reshape(h, w, 4)[::-1]
    while len(px) > T: px = (px[0::2, 0::2] + px[1::2, 0::2] + px[0::2, 1::2] + px[1::2, 1::2]) / 4
    return px
base, mr = image(bsdf.inputs["Base Color"]), image(bsdf.inputs["Metallic"]); L = base.copy(); L[..., 3] = mr[..., 2] if mr is not None else 0; L = np.clip(L, 0, 1); T = len(L); levels = []
while True:
    levels.append((L * 255 + .5).astype(np.uint8))
    if len(L) <= 16: break
    L = (L[0::2, 0::2] + L[1::2, 0::2] + L[0::2, 1::2] + L[1::2, 1::2]) / 4
V = np.concatenate([P, UV[:, :1], N, UV[:, 1:]], 1).astype("<f4")
with open(out, "wb") as f:
    f.write(struct.pack("<8f", 1347, len(V), T, len(levels), *[float(x) for x in half], 0.)); f.write(V.tobytes()); [f.write(x.tobytes()) for x in levels]
print("DONE", out, "triangles", len(V) // 3, "half", half, "levels", len(levels), "colour", levels[-1][..., :3].mean((0, 1)), "metal", levels[-1][..., 3].mean() / 255)
