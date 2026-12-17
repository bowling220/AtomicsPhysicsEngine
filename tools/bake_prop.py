# Turns a heavy textured .glb into a light prop for Day at the Beach. Two kinds: something round and upright (a can, a
# bottle), or, with "flat" as the fourth word, something flat that lies on its back (a shovel).
# Run with Blender, in the background:
#   blender -b --factory-startup -P bake_prop.py -- in.glb out.prop [texture size] [round|flat] [picture.png]
# Rays shot at the original from all round give a clean new mesh (a side and two caps) and one clean picture: the side
# unrolled in the upper half, the top and the bottom in the lower half. A flat thing keeps its own shape with fewer triangles;
# its picture is the view from above in the upper half and the view from below in the lower half.
# out.prop: 4 floats (1347, vertices, texture size, mip levels), 3 floats (half sizes) and 1 unused; then for each vertex
# (x, y, z, u, nx, ny, nz, v), three to a triangle, positions divided by the half sizes; then RGBA8 pixels, all levels. A: metal.
import bpy, sys, struct, numpy as np
from mathutils.bvhtree import BVHTree
a = sys.argv[sys.argv.index("--") + 1:]; src, out = a[0], a[1]; T = int(a[2]) if len(a) > 2 else 2048; flat = len(a) > 3 and a[3] == "flat"
bpy.ops.object.select_all(action="SELECT"); bpy.ops.object.delete(); bpy.ops.import_scene.gltf(filepath=src)
ob = [o for o in bpy.context.scene.objects if o.type == "MESH"][0]; me = ob.data; me.calc_loop_triangles(); n = len(me.loop_triangles)
co = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3) @ np.array(ob.matrix_world)[:3, :3].T
co = np.stack([co[:, 0], co[:, 2], -co[:, 1]], 1); mid = (co.max(0) + co.min(0)) / 2; half = (co.max(0) - co.min(0)) / 2; co = (co - mid) / half   # y up, every half size 1
tv = np.empty(n * 3, np.int32); me.loop_triangles.foreach_get("vertices", tv); tv = tv.reshape(-1, 3); tl = np.empty(n * 3, np.int32); me.loop_triangles.foreach_get("loops", tl); tl = tl.reshape(-1, 3)
uv = np.empty(len(me.loops) * 2, np.float32); me.uv_layers[0].data.foreach_get("uv", uv); uv = uv.reshape(-1, 2)
tree = BVHTree.FromPolygons(co.tolist(), tv.tolist(), all_triangles=True)
bsdf = next(x for x in me.materials[0].node_tree.nodes if x.type == "BSDF_PRINCIPLED")
def image(sock):
    nd = sock.links[0].from_node
    while nd.type != "TEX_IMAGE": nd = nd.inputs[0].links[0].from_node
    px = np.empty(nd.image.size[0] * nd.image.size[1] * 4, np.float32); nd.image.pixels.foreach_get(px); return px.reshape(nd.image.size[1], nd.image.size[0], 4)
base, mr = image(bsdf.inputs["Base Color"]), image(bsdf.inputs["Metallic"])
def look(img, u, v):
    h, w = img.shape[:2]; x, y = u * w - .5, v * h - .5; i, j = np.floor(x).astype(int), np.floor(y).astype(int); f, g = (x - i)[:, None], (y - j)[:, None]; p = lambda a, b: img[b % h, a % w]
    return (p(i, j) * (1 - f) + p(i + 1, j) * f) * (1 - g) + (p(i, j + 1) * (1 - f) + p(i + 1, j + 1) * f) * g
def shoot(O, D):   # hits: points and triangle numbers; a ray that finds nothing takes the nearest point
    P = np.empty_like(O); I = np.empty(len(O), np.int64)
    for k, (o, d) in enumerate(zip(O.tolist(), D.tolist())):
        p, _, i, _ = tree.ray_cast(o, d)
        if i is None: p, _, i, _ = tree.find_nearest([o[q] + d[q] * .3 for q in range(3)])
        P[k] = p; I[k] = i
    return P, I
def paint(O, D):
    P, I = shoot(O, D); A, B, C = (co[tv[I, k]] for k in range(3)); v0, v1, v2 = B - A, C - A, P - A; d = lambda a, b: (a * b).sum(1)
    d00, d01, d11, d20, d21 = d(v0, v0), d(v0, v1), d(v1, v1), d(v2, v0), d(v2, v1); den = np.maximum(d00 * d11 - d01 * d01, 1e-20); b = np.clip((d11 * d20 - d01 * d21) / den, 0, 1); c = np.clip((d00 * d21 - d01 * d20) / den, 0, 1 - b)
    U = uv[tl[I, 0]] * (1 - b - c)[:, None] + uv[tl[I, 1]] * b[:, None] + uv[tl[I, 2]] * c[:, None]; col = look(base, U[:, 0], U[:, 1])[:, :3]; return np.concatenate([col, look(mr, U[:, 0], U[:, 1])[:, 2:3]], 1)
H = T // 2; TOP = .985
def side(th, y): return np.stack([1.3 * np.cos(th), y, 1.3 * np.sin(th)], 1).astype(float), np.stack([-np.cos(th), 0 * y, -np.sin(th)], 1).astype(float)
def cap(x, z, s): return np.stack([x, 0 * x + 1.3 * s, z], 1).astype(float), np.stack([0 * x, 0 * x - s, 0 * x], 1).astype(float)
img = np.zeros((T, T, 4), np.float32); vt = []
if flat:
    g = (np.arange(T) + .5) / T * 2 - 1; q = (np.arange(H) + .5) / H * 2 - 1; X, Z = np.meshgrid(g, q)
    for k, s in enumerate((1, -1)): img[k * H:(k + 1) * H] = paint(*cap(X.ravel(), Z.ravel(), s)).reshape(H, T, 4)
    bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); bpy.context.view_layer.objects.active = ob; bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=1e-5); bpy.ops.object.mode_set(mode="OBJECT")
    if me.has_custom_normals: bpy.ops.mesh.customdata_custom_splitnormals_clear()
    m = ob.modifiers.new("d", "DECIMATE"); m.ratio = 7000 / len(me.polygons); m.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier="d"); bpy.ops.object.shade_smooth()
    me = ob.data; me.calc_loop_triangles(); c = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", c); c = c.reshape(-1, 3); w = np.empty(len(me.vertices) * 3, np.float32); me.vertex_normals.foreach_get("vector", w); w = w.reshape(-1, 3)
    i3 = np.empty(len(me.loop_triangles) * 3, np.int32); me.loop_triangles.foreach_get("vertices", i3); yup = lambda v: np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1); P = ((yup(c) - mid) / half)[i3]; N = yup(w)[i3]
    up = np.repeat(N.reshape(-1, 3, 3).sum(1)[:, 1] >= 0, 3); vt.append(np.concatenate([P, (P[:, :1] + 1) / 2, N, np.where(up, 0, .5)[:, None] + (P[:, 2:] + 1) / 4], 1))
else:
    g = (np.arange(T) + .5) / T; th, y = np.meshgrid(g * 2 * np.pi, 1 - (np.arange(H) + .5) / H * 2); img[:H] = paint(*side(th.ravel(), np.clip(y.ravel(), -TOP, TOP))).reshape(H, T, 4)
    q = (np.arange(H) + .5) / H * 2 - 1; X, Z = np.meshgrid(q, q); r = np.maximum(np.hypot(X, Z) / .985, 1)
    for k, s in enumerate((1, -1)): img[H:, k * H:(k + 1) * H] = paint(*cap((X / r).ravel(), (Z / r).ravel(), s)).reshape(H, H, 4)
    # the mesh: rings round the side, then rings on the caps that start on the side's last ring
    S, ys = 64, np.concatenate([np.linspace(-TOP, -.8, 10), np.linspace(-.8, .74, 10)[1:], np.linspace(.74, TOP, 13)[1:]])
    def normals(G, flip):
        du = np.roll(G[:, :-1], -1, 1) - np.roll(G[:, :-1], 1, 1); dv = np.gradient(G[:, :-1], axis=0); N = np.cross(du * half, dv * half) * flip; N /= np.maximum(np.linalg.norm(N, axis=2, keepdims=True), 1e-9); return np.concatenate([N, N[:, :1]], 1)
    def sheet(G, U, N):
        V = np.concatenate([G, U[..., :1], N, U[..., 1:]], 2); a, b, c, d = V[:-1, :-1], V[:-1, 1:], V[1:, :-1], V[1:, 1:]; vt.append(np.stack([a, b, d, a, d, c], 2).reshape(-1, 8))
    tg = np.linspace(0, 2 * np.pi, S + 1); t2, y2 = np.meshgrid(tg, ys); P, _ = shoot(*side(t2.ravel(), y2.ravel())); G = P.reshape(len(ys), S + 1, 3); G[:, -1] = G[:, 0]
    N = normals(G, 1); N *= np.sign((N * G * [1, 0, 1]).sum()); sheet(G, np.dstack([t2 / (2 * np.pi), (1 - y2) / 4]), N)
    for k, (s, e) in enumerate(((1, G[-1]), (-1, G[0]))):
        rr = np.linspace(1, 0, 33)[:, None]; E = e[None] * rr[..., None]; P, _ = shoot(*cap(E[1:, :, 0].ravel(), E[1:, :, 2].ravel(), s)); C = E.copy(); C[1:] = P.reshape(32, S + 1, 3); C[:, -1] = C[:, 0]
        N = normals(C, 1); N[-1] = [0, s, 0]; N *= np.sign((N[..., 1] * s).sum()); sheet(C, np.dstack([(k + (E[..., 0] + 1) / 2) / 2, .5 + (E[..., 2] + 1) / 4]), N)
V = np.concatenate(vt).astype("<f4"); srgb = lambda b: np.where(b <= .0031308, b * 12.92, 1.055 * np.clip(b, 0, 1) ** (1 / 2.4) - .055)
L = np.clip(img, 0, 1); levels = []
# .pixels gives the picture's own numbers, which are already display values: keep them
while True:
    levels.append((L * 255 + .5).astype(np.uint8))
    if len(L) <= 16: break
    L = (L[0::2, 0::2] + L[1::2, 0::2] + L[0::2, 1::2] + L[1::2, 1::2]) / 4
with open(out, "wb") as f:
    f.write(struct.pack("<8f", 1347, len(V), T, len(levels), *[float(x) for x in half], 0.)); f.write(V.tobytes()); [f.write(x.tobytes()) for x in levels]
if len(a) > 4:   # a picture to look at
    bi = bpy.data.images.new("p", T, T); p = np.ones((T, T, 4), np.float32); p[..., :3] = levels[0][::-1, :, :3] / 255; bi.pixels.foreach_set(p.ravel()); bi.filepath_raw = a[4]; bi.file_format = "PNG"; bi.save()
print("DONE triangles", len(V) // 3, "half", half, "levels", len(levels), "metal", np.percentile(img[:H, :, 3], [5, 50, 95]))
