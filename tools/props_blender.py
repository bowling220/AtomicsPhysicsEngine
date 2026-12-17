"""AtomicsVoxelEngine — model the room's spawnable props in Blender and pack them into ONE atlas file.

Run inside Blender (MCP execute_blender_code: exec(open(path).read())) or headless:
    blender -b -P tools/props_blender.py
Builds every prop from bmesh parts (bevelled boxes, lathed profiles, swept tubes, tori) in a scene
"AVE_Props" laid out on a grid for inspection, then writes assets/props/props.atri:

    standard ATR1 (see tools/prefab_bake.py; engine loader features.h loadAtri): materials, triangles in metres,
    Y up, each prop x/z centred with its base at y = 0; uvs are zero (no masks)
    + trailer "PIDX" u16 propCount, per prop: u8 nameLen name, u8 catLen category, u32 firstTri, u32 triCount,
      u8 flags (1 = explosive, 2 = thin/hollow: physics keeps 2 cm cells touched by any 1 cm voxel)
loadAtri ignores the trailer; props.h reads it.
"""
import bpy, bmesh, math, struct, os
from mathutils import Matrix, Vector

ROOT = r'G:\AtomicsVoxelEngine'
OUT = os.path.join(ROOT, 'assets', 'props', 'props.atri')
EXPLOSIVE, THIN = 1, 2
MATN = []
COL = {'oak': (0.64, 0.45, 0.28), 'walnut': (0.32, 0.21, 0.14), 'chair wood': (0.44, 0.29, 0.19), 'red fabric': (0.6, 0.13, 0.11),
       'steel': (0.55, 0.57, 0.6), 'chrome': (0.8, 0.82, 0.85), 'black': (0.05, 0.05, 0.05), 'ceramic': (0.93, 0.92, 0.88),
       'paper': (0.95, 0.93, 0.86), 'cardboard': (0.72, 0.56, 0.36), 'tape': (0.8, 0.74, 0.6), 'lampshade': (0.98, 0.92, 0.76),
       'book blue': (0.14, 0.24, 0.52), 'book green': (0.16, 0.42, 0.24), 'book yellow': (0.84, 0.66, 0.18), 'book red': (0.58, 0.14, 0.14),
       'plastic red': (0.8, 0.1, 0.08), 'plastic blue': (0.1, 0.3, 0.8), 'plastic yellow': (0.95, 0.8, 0.1), 'rubber': (0.86, 0.24, 0.13),
       'glass': (0.7, 0.85, 0.9), 'copper': (0.72, 0.42, 0.2), 'explosive red': (0.75, 0.08, 0.05)}


def mid(n):
    if n not in MATN: MATN.append(n)
    return MATN.index(n)


def T(x=0, y=0, z=0): return Matrix.Translation((x, y, z))
def RX(a): return Matrix.Rotation(a, 4, 'X')
def RY(a): return Matrix.Rotation(a, 4, 'Y')
def RZ(a): return Matrix.Rotation(a, 4, 'Z')
def S(x, y, z): return Matrix.Diagonal((x, y, z, 1))


# ------------------------------------------------------------------ parts (each returns a bmesh; faces may carry material_index into a mat list)
def bcube(sx, sy, sz, bev=0.0):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts: v.co = Vector((v.co.x * sx, v.co.y * sy, v.co.z * sz))
    if bev > 0:
        bmesh.ops.bevel(bm, geom=list(bm.edges) + list(bm.verts), offset=min(bev, 0.49 * min(sx, sy, sz)), segments=2, profile=0.5, affect='EDGES', clamp_overlap=True)
    return bm


def bcyl(r1, r2, h, seg=24):   # base at z = 0
    bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg, radius1=r1, radius2=r2, depth=h)
    for v in bm.verts: v.co.z += h / 2
    return bm


def bsph(r, seg=20, rings=12):
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=rings, radius=r); return bm


def blathe(prof, seg=32, mats=None):
    """prof: [(r, z), ...] (closed through the axis when it starts/ends at r = 0). mats: per-segment material index."""
    bm = bmesh.new(); rings = []
    for (r, z) in prof:
        rings.append([bm.verts.new((r * math.cos(2 * math.pi * k / seg), r * math.sin(2 * math.pi * k / seg), z)) for k in range(seg)])
    for i in range(len(prof) - 1):
        for k in range(seg):
            a, b, c, d = rings[i][k], rings[i][(k + 1) % seg], rings[i + 1][(k + 1) % seg], rings[i + 1][k]
            if prof[i][0] < 1e-9: f = bm.faces.new((a, c, d)) if prof[i + 1][0] > 1e-9 else None
            elif prof[i + 1][0] < 1e-9: f = bm.faces.new((a, b, c))
            else: f = bm.faces.new((a, b, c, d))
            if f is not None and mats: f.material_index = mats[i]
    return bm


def bshell(outer, t, seg=32):   # open-top vessel: outer profile from the axis at the bottom up to the rim, wall thickness t
    inner = [(max(r - t, 0.0) if r > 1e-9 else 0.0, z + t) for (r, z) in outer]
    rim = outer[-1]
    prof = outer + [(rim[0] - t * 0.5, rim[1] + t * 0.3)] + inner[::-1][:-1] + [(0.0, inner[0][1])]
    return blathe(prof, seg)


def btorus(R, r, seg1=32, seg2=10, a0=0.0, a1=2 * math.pi):
    bm = bmesh.new(); full = abs(a1 - a0 - 2 * math.pi) < 1e-6; n1 = seg1 if full else seg1 + 1; rings = []
    for i in range(n1):
        a = a0 + (a1 - a0) * i / seg1; c, s = math.cos(a), math.sin(a)
        rings.append([bm.verts.new(((R + r * math.cos(2 * math.pi * j / seg2)) * c, (R + r * math.cos(2 * math.pi * j / seg2)) * s, r * math.sin(2 * math.pi * j / seg2))) for j in range(seg2)])
    for i in range(seg1 if full else seg1):
        A, B = rings[i], rings[(i + 1) % n1]
        for j in range(seg2): bm.faces.new((A[j], A[(j + 1) % seg2], B[(j + 1) % seg2], B[j]))
    if not full: bm.faces.new(rings[0]); bm.faces.new(rings[-1][::-1])
    return bm


def btube(pts, r, seg=12):
    bm = bmesh.new(); pts = [Vector(p) for p in pts]; rings = []; up = Vector((0, 0, 1))
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        if i == 0 and abs(d.dot(up)) > 0.95: up = Vector((1, 0, 0))
        u = (up - d * up.dot(d)).normalized(); w = d.cross(u).normalized(); up = u   # parallel transport: no twist
        rings.append([bm.verts.new(p + (u * math.cos(2 * math.pi * k / seg) + w * math.sin(2 * math.pi * k / seg)) * r) for k in range(seg)])
    for i in range(len(rings) - 1):
        for k in range(seg): bm.faces.new((rings[i][k], rings[i][(k + 1) % seg], rings[i + 1][(k + 1) % seg], rings[i + 1][k]))
    bm.faces.new(rings[0]); bm.faces.new(rings[-1][::-1])
    return bm


def bslab(n, x0, x1, zb, zt, sy):   # bent slab along x: bottom zb(u), top zt(u), width sy (centred on y)
    bm = bmesh.new(); B, Tp = [], []
    for i in range(n + 1):
        u = i / n; x = x0 + (x1 - x0) * u
        B.append((bm.verts.new((x, -sy / 2, zb(u))), bm.verts.new((x, sy / 2, zb(u)))))
        Tp.append((bm.verts.new((x, -sy / 2, zt(u))), bm.verts.new((x, sy / 2, zt(u)))))
    for i in range(n):
        bm.faces.new((B[i][0], B[i + 1][0], B[i + 1][1], B[i][1])); bm.faces.new((Tp[i][0], Tp[i][1], Tp[i + 1][1], Tp[i + 1][0]))
        bm.faces.new((B[i][0], Tp[i][0], Tp[i + 1][0], B[i + 1][0])); bm.faces.new((B[i][1], B[i + 1][1], Tp[i + 1][1], Tp[i][1]))
    bm.faces.new((B[0][0], B[0][1], Tp[0][1], Tp[0][0])); bm.faces.new((B[n][0], Tp[n][0], Tp[n][1], B[n][1]))
    return bm


def bprism(poly, h):   # extruded convex polygon (x, y) from z = 0 to h
    bm = bmesh.new(); b = [bm.verts.new((x, y, 0)) for x, y in poly]; t = [bm.verts.new((x, y, h)) for x, y in poly]; n = len(poly)
    bm.faces.new(b[::-1]); bm.faces.new(t)
    for i in range(n): bm.faces.new((b[i], b[(i + 1) % n], t[(i + 1) % n], t[i]))
    return bm


class Prop:
    def __init__(s, name, cat, flags=0): s.name, s.cat, s.flags, s.tris = name, cat, flags, []

    def add(s, bm, mat, M=Matrix()):
        bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=1e-7)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bmesh.ops.triangulate(bm, faces=list(bm.faces))
        mats = [mat] if isinstance(mat, str) else mat
        for f in bm.faces:
            if f.calc_area() < 1e-12: continue
            v = [M @ x.co for x in f.verts]
            s.tris.append((v[0], v[1], v[2], mid(mats[min(f.material_index, len(mats) - 1)])))
        bm.free(); return s


PROPS = []
def P(name, cat, flags=0):
    p = Prop(name, cat, flags); PROPS.append(p); return p


# ================================================================== furniture
def table():
    p = P('table', 'furniture')
    # top: thick plank with a rounded edge, two breadboard ends, a thin chamfer band underneath
    p.add(bcube(1.08, 0.8, 0.028, 0.009), 'oak', T(0, 0, 0.746))
    for x in (-0.57, 0.57): p.add(bcube(0.06, 0.8, 0.03, 0.01), 'walnut', T(x, 0, 0.745))
    for k in range(5): p.add(bcube(1.06, 0.0015, 0.0015), 'walnut', T(0, -0.32 + k * 0.16, 0.7605))   # plank seams
    p.add(bcube(1.1, 0.72, 0.01, 0.004), 'oak', T(0, 0, 0.727))
    # aprons with a bead along the bottom edge
    for y in (-0.33, 0.33):
        p.add(bcube(0.98, 0.022, 0.085, 0.003), 'oak', T(0, y, 0.68))
        p.add(btube([(-0.49, y * 1.035, 0.64), (0.49, y * 1.035, 0.64)], 0.006, 10), 'oak')
    for x in (-0.53, 0.53):
        p.add(bcube(0.022, 0.6, 0.085, 0.003), 'oak', T(x, 0, 0.68))
        p.add(btube([(x * 1.02, -0.3, 0.64), (x * 1.02, 0.3, 0.64)], 0.006, 10), 'oak')
    # turned legs: square block at the top, vase and ring turnings, a tapered foot
    leg = [(0, 0), (0.02, 0), (0.024, 0.008), (0.024, 0.02), (0.018, 0.03), (0.015, 0.12), (0.017, 0.2), (0.021, 0.3), (0.026, 0.4),
           (0.027, 0.44), (0.022, 0.47), (0.03, 0.49), (0.03, 0.505), (0.022, 0.52), (0.02, 0.6), (0, 0.6)]
    for x in (-0.54, 0.54):
        for y in (-0.34, 0.34):
            p.add(blathe(leg, 28), 'oak', T(x, y, 0))
            p.add(bcube(0.05, 0.05, 0.135, 0.004), 'oak', T(x, y, 0.665))
    # H stretcher
    for x in (-0.54, 0.54): p.add(btube([(x, -0.34, 0.14), (x, 0.34, 0.14)], 0.011, 14), 'oak')
    p.add(btube([(-0.54, 0, 0.14), (0.54, 0, 0.14)], 0.011, 14), 'oak')
table()


def chair():
    p = P('chair', 'furniture')
    p.add(bcube(0.44, 0.42, 0.035, 0.008), 'chair wood', T(0, 0, 0.4475))
    p.add(bcube(0.39, 0.37, 0.045, 0.02), 'red fabric', T(0, 0.005, 0.487))                # cushion
    for y in (-0.18, 0.19): p.add(btube([(-0.19, y, 0.468), (0.19, y, 0.468)], 0.004, 8), 'tape')   # piping
    for x in (-0.19, 0.19): p.add(btube([(x, -0.18, 0.468), (x, 0.19, 0.468)], 0.004, 8), 'tape')
    for i in range(3):
        for j in range(3): p.add(bsph(0.006, 10, 6), 'red fabric', T(-0.1 + i * 0.1, -0.08 + j * 0.09, 0.508) @ S(1, 1, 0.5))   # buttons
    front = [(0, 0), (0.014, 0), (0.017, 0.01), (0.014, 0.04), (0.017, 0.15), (0.02, 0.2), (0.016, 0.24), (0.019, 0.3), (0.019, 0.43), (0, 0.43)]
    for x in (-0.19, 0.19):
        p.add(blathe(front, 20), 'chair wood', T(x, 0.18, 0))                               # turned front legs
        # back legs: splayed at the floor, curving back through the seat into the posts
        p.add(btube([(x, -0.21, 0.0), (x, -0.185, 0.2), (x, -0.18, 0.43), (x, -0.195, 0.65), (x, -0.215, 0.92)], 0.018, 14), 'chair wood')
        p.add(bsph(0.022, 14, 8), 'chair wood', T(x, -0.215, 0.935))                        # post finials
        p.add(btube([(x, -0.19, 0.15), (x, 0.18, 0.15)], 0.009, 10), 'chair wood')        # side stretchers
    p.add(btube([(-0.19, 0.18, 0.2), (0.19, 0.18, 0.2)], 0.009, 10), 'chair wood')         # front stretcher
    p.add(btube([(-0.19, 0.0, 0.15), (0.19, 0.0, 0.15)], 0.009, 10), 'chair wood')
    # curved back slats (bowed backwards) and a shaped crest rail
    for z in (0.6, 0.7, 0.8):
        yb = -0.19 - (z - 0.43) * 0.07
        p.add(bslab(16, -0.18, 0.18, lambda u, z=z: z - 0.022, lambda u, z=z: z + 0.022, 0.016), 'chair wood',
              T(0, yb, 0) @ S(1, 1, 1))
    p.add(bslab(20, -0.2, 0.2, lambda u: 0.86, lambda u: 0.9 + 0.025 * math.sin(math.pi * u), 0.024), 'chair wood', T(0, -0.211, 0))
chair()


def bookshelf():
    p = P('bookshelf', 'furniture')
    for x in (-0.39, 0.39): p.add(bcube(0.02, 0.3, 1.8, 0.003), 'walnut', T(x, 0, 0.9))
    p.add(bcube(0.76, 0.01, 1.78), 'walnut', T(0, 0.145, 0.9))
    for k in range(7): p.add(bcube(0.0015, 0.003, 1.76), 'black', T(-0.33 + k * 0.11, 0.139, 0.9))   # back panel boards
    for z in (0.03, 0.45, 0.85, 1.25, 1.65, 1.79):
        p.add(bcube(0.76, 0.28, 0.02, 0.002), 'walnut', T(0, 0.005, z))
        p.add(bcube(0.76, 0.012, 0.028, 0.004), 'walnut', T(0, -0.137, z - 0.004))            # shelf lip
    p.add(bcube(0.8, 0.03, 0.08, 0.006), 'walnut', T(0, -0.14, 0.04))                         # plinth
    p.add(bcube(0.86, 0.04, 0.015, 0.003), 'walnut', T(0, -0.14, 0.004))
    # crown: three stepped mouldings
    p.add(bcube(0.84, 0.32, 0.025, 0.008), 'walnut', T(0, -0.005, 1.8125))
    p.add(bcube(0.88, 0.34, 0.018, 0.006), 'walnut', T(0, -0.012, 1.833))
    p.add(btube([(-0.44, -0.18, 1.845), (0.44, -0.18, 1.845)], 0.01, 12), 'walnut')
    for x in (-0.39, 0.39): p.add(bcube(0.03, 0.025, 1.7, 0.006), 'walnut', T(x, -0.15, 0.9))   # face frame stiles
    for k in range(2):   # a few pulls of a drawer row under the bottom shelf
        p.add(bsph(0.008, 12, 8), 'copper', T(-0.18 + k * 0.36, -0.158, 0.04))
bookshelf()


def floor_lamp():
    p = P('floor lamp', 'furniture')
    p.add(blathe([(0, 0), (0.145, 0), (0.148, 0.006), (0.145, 0.014), (0.128, 0.026), (0.05, 0.036), (0.03, 0.046), (0.028, 0.06), (0, 0.06)], 48), 'steel')
    p.add(btorus(0.138, 0.004, 48, 8), 'chrome', T(0, 0, 0.013))
    pole = [(0, 0.05), (0.012, 0.05), (0.012, 0.6), (0.017, 0.61), (0.017, 0.63), (0.012, 0.64), (0.011, 1.3), (0, 1.3)]
    p.add(blathe(pole, 20), 'chrome')
    p.add(bcyl(0.02, 0.02, 0.05, 20), 'black', T(0, 0, 1.3))
    p.add(bcube(0.012, 0.02, 0.012, 0.003), 'black', T(0.02, 0, 1.32))                       # switch
    for a in range(3):   # harp arms
        c, s_ = math.cos(a * 2.094), math.sin(a * 2.094)
        p.add(btube([(0.01 * c, 0.01 * s_, 1.34), (0.1 * c, 0.1 * s_, 1.3)], 0.003, 6), 'chrome')
    p.add(blathe([(0, 1.34), (0.02, 1.34), (0.03, 1.37), (0.033, 1.41), (0.024, 1.45), (0.01, 1.46), (0, 1.46)], 24), 'ceramic')   # bulb
    shade = [(0.18, 1.27), (0.15, 1.40), (0.11, 1.58), (0.104, 1.58), (0.144, 1.40), (0.174, 1.27), (0.18, 1.27)]
    p.add(blathe(shade, 64), 'lampshade')
    p.add(btorus(0.179, 0.005, 64, 8), 'tape', T(0, 0, 1.272))
    p.add(btorus(0.109, 0.004, 48, 8), 'tape', T(0, 0, 1.578))
bookshelf_ = None
floor_lamp()


def potted_plant():
    p = P('potted plant', 'furniture')
    p.add(bshell([(0, 0), (0.1, 0), (0.105, 0.01), (0.13, 0.24), (0.14, 0.255), (0.14, 0.27)], 0.012, 48), 'ceramic')
    p.add(btorus(0.138, 0.01, 48, 10), 'ceramic', T(0, 0, 0.265))
    p.add(bcyl(0.125, 0.125, 0.02, 40), 'soil', T(0, 0, 0.23))
    import random; rnd = random.Random(7)
    for k in range(14):   # arching leaves: a bent slab rotated round the stem
        a = k * 2.399; L = rnd.uniform(0.28, 0.46); up = rnd.uniform(0.25, 0.55)
        leaf = bslab(14, 0.0, L, lambda u, L=L, up=up: up * L * math.sin(math.pi * 0.85 * u) - 0.004,
                     lambda u, L=L, up=up: up * L * math.sin(math.pi * 0.85 * u) + 0.004, 0.05)
        for v in leaf.verts:   # taper to a point
            u = max(0.0, min(1.0, v.co.x / L)); v.co.y *= (math.sin(math.pi * min(1.0, u * 1.1 + 0.05))) ** 0.7
        p.add(leaf, 'leaves' if k % 3 else 'leaves light', T(0, 0, 0.24 + rnd.uniform(0, 0.12)) @ RZ(a) @ RY(-rnd.uniform(0.3, 0.8)))
    p.add(bcyl(0.012, 0.008, 0.2, 10), 'bark', T(0, 0, 0.23))
potted_plant()


def cardboard_box(s):
    p = P('cardboard box %d' % int(s * 100), 'furniture')
    p.add(bcube(s, s, s, 0.004), 'cardboard', T(0, 0, s / 2))
    p.add(bcube(0.004, s * 0.98, 0.003), 'black', T(0, 0, s + 0.0005))                # flap seam
    p.add(bcube(0.06, s + 0.004, 0.002), 'tape', T(0, 0, s + 0.001))
    for y in (-1, 1): p.add(bcube(0.06, 0.002, s * 0.3), 'tape', T(0, y * (s / 2 + 0.001), s * 0.85))
for s in (0.4, 0.3, 0.2): cardboard_box(s)


# ================================================================== books
def hardcover(col):
    p = P('hardcover (%s)' % col.split()[1], 'books')
    for x in (-0.018, 0.018): p.add(bcube(0.004, 0.18, 0.26, 0.0015), col, T(x, 0, 0.13))
    p.add(bcyl(0.02, 0.02, 0.26, 20), col, T(0, -0.088, 0) @ S(1, 0.35, 1))
    p.add(bcube(0.032, 0.172, 0.25, 0.001), 'paper', T(0, 0.006, 0.13))
    for z in (0.03, 0.23): p.add(bcube(0.04, 0.003, 0.008), 'book yellow' if col != 'book yellow' else 'black', T(0, -0.0955, z))   # spine bands
for c in ('book blue', 'book red', 'book green', 'book yellow'): hardcover(c)


def open_book():
    p = P('open book', 'books')
    for sgn in (-1, 1):
        p.add(bcube(0.18, 0.26, 0.004, 0.0015), 'book red', T(sgn * 0.092, 0, 0.002))
        x0, x1 = (0.004, 0.172) if sgn > 0 else (-0.004, -0.172)
        p.add(bslab(16, x0, x1, lambda u: 0.004, lambda u: 0.006 + 0.016 * math.cos(u * math.pi / 2) ** 0.5 * (1 - 0.35 * u), 0.25), 'paper')
        for k in range(3):   # loose pages lifting off the block
            h = 0.022 + 0.008 * k
            p.add(bslab(16, x0, x0 + (x1 - x0) * (0.97 - 0.06 * k), lambda u, h=h: h * math.sin(math.pi * (0.5 + 0.5 * u)) + 0.004 * (1 - u) + 0.017,
                        lambda u, h=h: h * math.sin(math.pi * (0.5 + 0.5 * u)) + 0.004 * (1 - u) + 0.018, 0.248), 'paper')
    p.add(bcyl(0.006, 0.006, 0.26, 12), 'book red', T(0, 0.13, 0.004) @ RX(math.pi / 2))
open_book()


def paperback():
    p = P('paperback', 'books')
    p.add(bcube(0.026, 0.11, 0.18, 0.002), 'book blue', T(0, 0, 0.09))
    p.add(bcube(0.0225, 0.106, 0.176, 0.0005), 'paper', T(0, 0.003, 0.09))
paperback()


def notebook():
    p = P('spiral notebook', 'books')
    p.add(bcube(0.15, 0.21, 0.012, 0.001), 'paper', T(0.005, 0, 0.007))
    for z in (0.0005, 0.0135): p.add(bcube(0.16, 0.21, 0.001), 'black', T(0.005, 0, z))
    for k in range(19): p.add(btorus(0.008, 0.0012, 16, 6), 'chrome', T(-0.075, -0.095 + k * 0.0105, 0.007) @ RX(math.pi / 2))
notebook()


# ================================================================== kitchen
def tap():
    p = P('kitchen tap', 'kitchen')
    p.add(bcyl(0.032, 0.029, 0.012, 32), 'chrome')
    p.add(bcyl(0.022, 0.022, 0.16, 32), 'chrome', T(0, 0, 0.01))
    arc = [(0.09 - 0.09 * math.cos(a), 0, 0.17 + 0.09 * math.sin(a)) for a in [i * math.pi / 16 for i in range(17)]]
    arc = [(0, 0, 0.165)] + arc + [(0.18, 0, 0.13)]
    p.add(btube(arc, 0.011, 16), 'chrome')
    p.add(bcyl(0.013, 0.013, 0.012, 16), 'black', T(0.18, 0, 0.12))
    p.add(bcyl(0.016, 0.016, 0.03, 16), 'chrome', T(0, -0.012, 0.12) @ RX(math.pi / 2))
    p.add(bcube(0.012, 0.08, 0.008, 0.003), 'chrome', T(0, -0.07, 0.135) @ RX(-0.35))
tap()


def pot():
    p = P('cooking pot', 'kitchen', THIN)
    p.add(bshell([(0, 0), (0.105, 0), (0.115, 0.008), (0.115, 0.14), (0.12, 0.146)], 0.004, 48), 'steel')
    for sgn in (-1, 1): p.add(btorus(0.022, 0.006, 16, 8, -math.pi / 2, math.pi / 2), 'black', T(sgn * 0.118, 0, 0.115) @ RZ(0 if sgn > 0 else math.pi) @ RX(math.pi / 2))
pot()


def pot_lid():
    p = P('pot lid', 'kitchen', THIN)
    p.add(blathe([(0, 0), (0.12, 0), (0.12, 0.005), (0.06, 0.018), (0, 0.022)], 48), 'steel')
    p.add(bsph(0.016, 16, 10), 'black', T(0, 0, 0.03) @ S(1, 1, 0.6))
pot_lid()


def pan():
    p = P('frying pan', 'kitchen', THIN)
    p.add(bshell([(0, 0), (0.1, 0), (0.115, 0.01), (0.13, 0.045)], 0.004, 48), 'black')
    p.add(bcube(0.17, 0.026, 0.012, 0.005), 'black', T(0.21, 0, 0.05) @ RY(-0.17))
    p.add(bcyl(0.012, 0.012, 0.02, 12), 'chrome', T(0.125, 0, 0.04) @ RY(math.pi / 2))
pan()


def mug():
    p = P('mug', 'kitchen', THIN)
    p.add(bshell([(0, 0), (0.036, 0), (0.04, 0.004), (0.04, 0.095)], 0.004, 40), 'ceramic')
    p.add(btorus(0.026, 0.006, 20, 10, -math.pi / 2, math.pi / 2), 'ceramic', T(0.036, 0, 0.05) @ RX(math.pi / 2))
mug()


def teacup():
    p = P('teacup', 'kitchen', THIN)
    p.add(bshell([(0, 0), (0.022, 0), (0.025, 0.006), (0.031, 0.022), (0.042, 0.058)], 0.003, 40), 'ceramic')
    p.add(btorus(0.014, 0.004, 16, 8, -math.pi / 2, math.pi / 2), 'ceramic', T(0.035, 0, 0.038) @ RX(math.pi / 2))
    p = P('saucer', 'kitchen', THIN)
    p.add(blathe([(0, 0), (0.04, 0), (0.075, 0.014), (0.073, 0.018), (0.04, 0.006), (0, 0.006)], 48), 'ceramic')
teacup()


def plate():
    p = P('plate', 'kitchen', THIN)
    p.add(blathe([(0, 0), (0.08, 0), (0.084, 0.006), (0.125, 0.02), (0.123, 0.024), (0.08, 0.01), (0, 0.01)], 48), 'ceramic')
plate()


def cutlery():
    p = P('fork', 'kitchen', THIN)
    p.add(bcube(0.11, 0.016, 0.004, 0.0015), 'chrome', T(-0.04, 0, 0.002))
    p.add(bcube(0.03, 0.01, 0.003, 0.001), 'chrome', T(0.03, 0, 0.004) @ RY(-0.12))
    p.add(bcube(0.012, 0.022, 0.003, 0.001), 'chrome', T(0.048, 0, 0.006))
    for k in range(4): p.add(bcube(0.045, 0.0035, 0.0025, 0.0008), 'chrome', T(0.075, -0.0081 + k * 0.0054, 0.007))
    p = P('knife', 'kitchen', THIN)
    p.add(bcube(0.1, 0.019, 0.013, 0.005), 'black', T(-0.05, 0, 0.0065))
    p.add(bcyl(0.004, 0.004, 0.02, 8), 'chrome', T(-0.06, 0, 0.0) )
    blade = [(0, -0.009), (0.11, -0.009), (0.13, -0.002), (0.12, 0.006), (0, 0.011)]
    p.add(bprism(blade, 0.002), 'chrome', T(0, 0, 0.0055))
    p = P('spoon', 'kitchen', THIN)
    p.add(bprism([(-0.1, -0.006), (0.04, -0.003), (0.04, 0.003), (-0.1, 0.006), (-0.106, 0)], 0.003), 'chrome', T(0, 0, 0.004))
    p.add(bshell([(0, 0), (0.016, 0.0), (0.021, 0.006)], 0.0015, 24), 'chrome', T(0.06, 0, 0) @ S(1.35, 1.0, 1.0))
cutlery()


def kettle():
    p = P('kettle', 'kitchen')
    p.add(blathe([(0, 0), (0.075, 0), (0.084, 0.004), (0.088, 0.012), (0.092, 0.03), (0.093, 0.11), (0.085, 0.14), (0.062, 0.175), (0.045, 0.186), (0, 0.186)], 64), 'chrome')
    p.add(btorus(0.088, 0.004, 64, 8), 'black', T(0, 0, 0.006))                               # base ring
    p.add(blathe([(0, 0.184), (0.047, 0.184), (0.05, 0.19), (0.04, 0.198), (0, 0.2)], 48), 'steel')   # lid
    p.add(blathe([(0, 0.198), (0.006, 0.198), (0.006, 0.206), (0.014, 0.214), (0.012, 0.226), (0, 0.23)], 24), 'black')   # knob
    for x in (-0.07, 0.07): p.add(bcyl(0.012, 0.012, 0.03, 12), 'black', T(x, 0, 0.14))      # handle mounts
    p.add(btube([(-0.07, 0, 0.165), (-0.055, 0, 0.24), (0, 0, 0.262), (0.055, 0, 0.24), (0.07, 0, 0.165)], 0.01, 14), 'black')
    p.add(btube([(0.085, 0, 0.04), (0.11, 0, 0.07), (0.13, 0, 0.12), (0.15, 0, 0.15)], 0.013, 16), 'chrome')   # spout
    p.add(btorus(0.009, 0.003, 16, 6), 'chrome', T(0.15, 0, 0.152) @ RY(-0.9))
kettle()


def wine_glass():
    p = P('wine glass', 'kitchen', THIN)
    p.add(blathe([(0, 0), (0.035, 0), (0.035, 0.003), (0.006, 0.008), (0.004, 0.09), (0.016, 0.1), (0.04, 0.14), (0.04, 0.2),
                  (0.037, 0.2), (0.037, 0.142), (0.014, 0.106), (0, 0.102)], 40), 'glass')
    p = P('bottle', 'kitchen')
    p.add(blathe([(0, 0), (0.034, 0), (0.037, 0.005), (0.037, 0.19), (0.032, 0.21), (0.016, 0.24), (0.014, 0.28), (0, 0.28)], 40), 'glass')
    p.add(bcyl(0.016, 0.016, 0.02, 24), 'plastic red', T(0, 0, 0.274))
    p.add(bcyl(0.0375, 0.0375, 0.07, 40), 'paper', T(0, 0, 0.07))
wine_glass()


# ================================================================== toys
def duck():
    p = P('rubber duck', 'toys')
    p.add(bsph(0.05), 'plastic yellow', T(0, 0, 0.04) @ S(1.25, 1.0, 0.8))
    p.add(bcyl(0.03, 0.0, 0.05, 16), 'plastic yellow', T(-0.055, 0, 0.05) @ RY(-1.1))
    p.add(bsph(0.033), 'plastic yellow', T(0.04, 0, 0.1))
    p.add(bsph(0.02, 16, 8), 'rubber', T(0.075, 0, 0.095) @ S(1, 0.8, 0.35))
    for y in (-0.019, 0.019): p.add(bsph(0.006, 10, 6), 'black', T(0.064, y, 0.11))
duck()


def toy_car():
    p = P('toy car', 'toys')
    body = bslab(24, -0.085, 0.085, lambda u: 0.022, lambda u: 0.05 + 0.006 * math.sin(math.pi * u) - 0.01 * max(0, 1 - u * 6) - 0.008 * max(0, u * 6 - 5), 0.072)
    bmesh.ops.bevel(body, geom=list(body.edges), offset=0.006, segments=2, affect='EDGES', clamp_overlap=True)
    p.add(body, 'plastic red')
    cab = bslab(16, -0.05, 0.03, lambda u: 0.05, lambda u: 0.083 - 0.02 * max(0, u * 3 - 2) - 0.012 * max(0, 1 - u * 4), 0.062)
    bmesh.ops.bevel(cab, geom=list(cab.edges), offset=0.006, segments=2, affect='EDGES', clamp_overlap=True)
    p.add(cab, 'plastic red')
    p.add(bcube(0.003, 0.056, 0.022, 0.001), 'glass', T(0.028, 0, 0.066) @ RY(-0.5))       # windscreen
    p.add(bcube(0.003, 0.056, 0.02, 0.001), 'glass', T(-0.049, 0, 0.066) @ RY(0.4))
    for y in (-0.0315, 0.0315): p.add(bcube(0.06, 0.002, 0.018, 0.0008), 'glass', T(-0.01, y, 0.068))
    for x in (-0.052, 0.052):
        for y in (-0.038, 0.038):
            tyre = blathe([(0.009, -0.009), (0.017, -0.009), (0.02, -0.006), (0.02, 0.006), (0.017, 0.009), (0.009, 0.009), (0.009, -0.009)], 28)
            p.add(tyre, 'black', T(x, y, 0.02) @ RX(math.pi / 2))
            p.add(blathe([(0, 0.0), (0.011, 0.0), (0.011, 0.004), (0.004, 0.0095), (0, 0.0095)], 20), 'chrome', T(x, y, 0.02) @ RX(-math.pi / 2 if y > 0 else math.pi / 2))
    for y in (-0.025, 0.025):
        p.add(bsph(0.007, 12, 8), 'plastic yellow', T(0.084, y, 0.038) @ S(0.5, 1, 1))     # headlights
        p.add(bcube(0.003, 0.012, 0.007, 0.001), 'explosive red', T(-0.086, y, 0.04))     # tail lights
    p.add(bcube(0.004, 0.07, 0.008, 0.002), 'chrome', T(0.087, 0, 0.026))                  # bumpers
    p.add(bcube(0.004, 0.07, 0.008, 0.002), 'chrome', T(-0.087, 0, 0.026))
toy_car()


def teddy():
    p = P('teddy bear', 'toys')
    fur, pad = 'cardboard', 'paper'
    p.add(bsph(0.05, 28, 16), fur, T(0, 0, 0.068) @ S(1, 0.85, 1.18))                       # body
    p.add(bsph(0.03, 20, 12), pad, T(0, -0.035, 0.07) @ S(1, 0.5, 1.2))                     # tummy patch
    p.add(bsph(0.043, 28, 16), fur, T(0, -0.004, 0.152))                                    # head
    for x in (-0.031, 0.031):
        p.add(bsph(0.017, 16, 10), fur, T(x, 0.002, 0.188) @ S(1, 0.6, 1))                  # ears
        p.add(bsph(0.01, 12, 8), pad, T(x, -0.006, 0.188) @ S(1, 0.4, 1))
    p.add(bsph(0.02, 18, 10), pad, T(0, -0.038, 0.142) @ S(1.1, 0.8, 0.8))                 # muzzle
    p.add(bsph(0.0075, 12, 8), 'black', T(0, -0.054, 0.149) @ S(1.2, 0.8, 0.8))            # nose
    p.add(btube([(0, -0.054, 0.142), (0, -0.054, 0.134)], 0.0012, 6), 'black')
    p.add(btorus(0.007, 0.0012, 12, 6, math.pi * 1.15, math.pi * 1.85), 'black', T(0, -0.054, 0.136) @ RX(math.pi / 2))   # smile
    for x in (-0.017, 0.017): p.add(bsph(0.0055, 12, 8), 'black', T(x, -0.036, 0.165))     # eyes
    for x in (-0.05, 0.05):   # arms reaching forward
        p.add(bsph(0.02, 14, 10), fur, T(x, -0.018, 0.085) @ RX(0.5) @ S(0.8, 0.8, 1.65))
        p.add(bsph(0.012, 12, 8), pad, T(x * 1.02, -0.04, 0.06) @ S(0.8, 0.5, 0.8))
    for x in (-0.03, 0.03):   # legs sticking forward, with foot pads
        p.add(bsph(0.023, 16, 10), fur, T(x, -0.035, 0.024) @ S(0.9, 1.45, 0.9))
        p.add(bsph(0.016, 14, 8), pad, T(x, -0.067, 0.026) @ S(1, 0.35, 1))
    p.add(btorus(0.01, 0.004, 12, 6), 'plastic red', T(-0.012, -0.036, 0.118) @ RY(math.pi / 2))   # bow tie
    p.add(btorus(0.01, 0.004, 12, 6), 'plastic red', T(0.012, -0.036, 0.118) @ RY(math.pi / 2))
    p.add(bsph(0.005, 10, 6), 'plastic red', T(0, -0.04, 0.118))
teddy()


def abc_block():
    p = P('ABC block', 'toys')
    bm = bcube(0.05, 0.05, 0.05, 0.004)
    for f in bm.faces:
        n = f.normal; a = max(range(3), key=lambda i: abs(n[i])); f.material_index = a if abs(n[a]) > 0.9 else 3
    p.add(bm, ['plastic red', 'plastic blue', 'plastic yellow', 'oak'], T(0, 0, 0.025))
    p.add(bprism([(-0.012, -0.015), (0.012, -0.015), (0.0, 0.016)], 0.002), 'paper', T(0, 0, 0.05))
abc_block()


def spinning_top():
    p = P('spinning top', 'toys')
    prof = [(0, 0), (0.008, 0.008), (0.042, 0.038), (0.045, 0.046), (0.04, 0.055), (0.02, 0.062), (0.006, 0.064), (0.006, 0.095), (0, 0.095)]
    p.add(blathe(prof, 40, [0, 1, 2, 1, 0, 0, 2, 2]), ['plastic red', 'plastic yellow', 'plastic blue'])
spinning_top()


def robot():
    p = P('toy robot', 'toys')
    p.add(bcube(0.06, 0.04, 0.07, 0.006), 'steel', T(0, 0, 0.09))
    p.add(bcube(0.04, 0.002, 0.03, 0.001), 'plastic blue', T(0, -0.02, 0.095))
    p.add(bcube(0.046, 0.042, 0.04, 0.008), 'steel', T(0, 0, 0.148))
    for x in (-0.011, 0.011): p.add(bsph(0.006, 10, 6), 'plastic yellow', T(x, -0.021, 0.152))
    p.add(btube([(0, 0, 0.168), (0, 0, 0.195)], 0.0018, 6), 'black'); p.add(bsph(0.006, 10, 6), 'plastic red', T(0, 0, 0.198))
    for x in (-0.04, 0.04): p.add(bcube(0.016, 0.018, 0.06, 0.005), 'steel', T(x, 0, 0.09))
    for x in (-0.016, 0.016): p.add(bcube(0.022, 0.03, 0.055, 0.004), 'black', T(x, 0, 0.0275))
robot()


def beach_ball():
    p = P('beach ball', 'toys')
    bm = bsph(0.12, 24, 14); cols = [0, 1, 2, 1, 3, 1]
    for f in bm.faces:
        c = f.calc_center_median()
        if abs(c.z) > 0.11: f.material_index = 1; continue
        sec = int(((math.atan2(c.y, c.x) + math.pi) / (2 * math.pi)) * 6) % 6; f.material_index = cols[sec]
    p.add(bm, ['plastic red', 'paper', 'plastic blue', 'plastic yellow'], T(0, 0, 0.12))
beach_ball()


# ================================================================== explosives
def dynamite():
    p = P('dynamite bundle', 'explosives', EXPLOSIVE)
    for (y, z) in ((-0.0145, 0.0145), (0.0145, 0.0145), (0, 0.04)):
        p.add(bcyl(0.014, 0.014, 0.2, 20), 'explosive red', T(-0.1, y, z) @ RY(math.pi / 2))
        p.add(bcyl(0.0125, 0.0125, 0.202, 20), 'paper', T(-0.101, y, z) @ RY(math.pi / 2))
    for x in (-0.05, 0.05): p.add(bcube(0.014, 0.062, 0.058, 0.01), 'black', T(x, 0, 0.0265))
    p.add(btube([(0.1, 0, 0.04), (0.13, 0, 0.05), (0.15, 0.02, 0.07), (0.16, 0.04, 0.06)], 0.0025, 8), 'tape')
dynamite()


def tnt_crate():
    p = P('TNT crate', 'explosives', EXPLOSIVE)
    p.add(bcube(0.3, 0.22, 0.2, 0.006), 'oak', T(0, 0, 0.1))
    for z in (0.02, 0.18): p.add(bcube(0.304, 0.224, 0.03, 0.004), 'walnut', T(0, 0, z))
    for x in (-0.13, 0.13): p.add(bcube(0.03, 0.224, 0.2, 0.004), 'walnut', T(x, 0, 0.1))
    for y in (-0.111, 0.111): p.add(bcube(0.16, 0.003, 0.08), 'explosive red', T(0, y, 0.1))
    p.add(bcube(0.16, 0.12, 0.003), 'explosive red', T(0, 0, 0.2015))
tnt_crate()


def bomb():
    p = P('round bomb', 'explosives', EXPLOSIVE)
    p.add(bsph(0.07, 32, 18), 'black', T(0, 0, 0.07))
    p.add(bcyl(0.022, 0.022, 0.025, 20), 'steel', T(0, 0, 0.13))
    p.add(btube([(0, 0, 0.15), (0.005, 0, 0.17), (0.02, 0.005, 0.185), (0.035, 0.01, 0.18)], 0.003, 8), 'tape')
bomb()


def gas_can():
    p = P('gas canister', 'explosives', EXPLOSIVE)
    p.add(blathe([(0, 0), (0.06, 0), (0.065, 0.01), (0.065, 0.2), (0.04, 0.24), (0.015, 0.25), (0, 0.25)], 40), 'explosive red')
    p.add(bcyl(0.012, 0.012, 0.035, 16), 'chrome', T(0, 0, 0.245))
    p.add(btorus(0.045, 0.005, 24, 8), 'chrome', T(0, 0, 0.28) @ RX(math.pi / 2))
    p.add(btorus(0.06, 0.006, 32, 8), 'black', T(0, 0, 0.004))
gas_can()


# ================================================================== random
def cone():
    p = P('traffic cone', 'random')
    p.add(bcube(0.3, 0.3, 0.03, 0.01), 'black', T(0, 0, 0.015))
    prof = [(0, 0.03), (0.13, 0.03), (0.1, 0.15), (0.085, 0.21), (0.06, 0.32), (0.046, 0.38), (0.024, 0.49), (0, 0.49)]
    p.add(blathe(prof, 40, [0, 0, 1, 0, 1, 0, 0]), ['rubber', 'paper'])
cone()


def barrel():
    p = P('barrel', 'random')
    prof = [(0, 0), (0.2, 0)] + [(0.2 + 0.028 * math.sin(math.pi * i / 12), 0.6 * i / 12) for i in range(1, 12)] + [(0.2, 0.6), (0, 0.6)]
    p.add(blathe(prof, 48), 'oak')
    for z in (0.05, 0.19, 0.41, 0.55): p.add(btorus(0.2 + 0.028 * math.sin(math.pi * z / 0.6) + 0.002, 0.005, 48, 6), 'steel', T(0, 0, z))
barrel()


def bucket():
    p = P('bucket', 'random', THIN)
    p.add(bshell([(0, 0), (0.1, 0), (0.13, 0.24)], 0.003, 48), 'steel')
    p.add(btorus(0.13, 0.003, 24, 6, 0, math.pi), 'steel', T(0, 0, 0.23) @ RX(math.pi / 2))
bucket()


def alarm_clock():
    p = P('alarm clock', 'random')
    p.add(bcyl(0.05, 0.05, 0.04, 40), 'plastic red', T(0, 0.02, 0.065) @ RX(math.pi / 2))
    p.add(bcyl(0.043, 0.043, 0.002, 40), 'paper', T(0, -0.0205, 0.065) @ RX(math.pi / 2))
    p.add(bcube(0.003, 0.002, 0.03), 'black', T(0, -0.022, 0.078)); p.add(bcube(0.022, 0.002, 0.003), 'black', T(0.009, -0.022, 0.065))
    for x in (-0.032, 0.032): p.add(bsph(0.022, 20, 10), 'chrome', T(x, 0, 0.115) @ S(1, 1, 0.7))
    for x in (-0.03, 0.03): p.add(bcyl(0.006, 0.004, 0.02, 10), 'black', T(x, 0, 0.0))
alarm_clock()


def hammer():
    p = P('hammer', 'random')
    p.add(bcube(0.28, 0.024, 0.03, 0.009), 'oak', T(-0.02, 0, 0.015))
    p.add(bcube(0.03, 0.06, 0.03, 0.004), 'steel', T(0.135, -0.02, 0.016))
    p.add(bcyl(0.016, 0.016, 0.03, 16), 'steel', T(0.135, -0.05, 0.016) @ RX(math.pi / 2) @ T(0, 0, -0.015))
    p.add(bcube(0.022, 0.06, 0.012, 0.003), 'steel', T(0.135, 0.035, 0.022) @ RX(-0.35))
hammer()


def football():
    p = P('football', 'toys')
    ico = bmesh.new(); bmesh.ops.create_icosphere(ico, subdivisions=0, radius=1.0); dirs = [v.co.normalized() for v in ico.verts]; ico.free()
    bm = bmesh.new(); bmesh.ops.create_icosphere(bm, subdivisions=3, radius=0.11)
    for f in bm.faces:
        c = f.calc_center_median().normalized(); f.material_index = 1 if max(c.dot(d) for d in dirs) > 0.955 else 0
    p.add(bm, ['paper', 'black'], T(0, 0, 0.11))
football()


def desk_lamp():
    p = P('desk lamp', 'random')
    p.add(bcyl(0.07, 0.065, 0.02, 40), 'black')
    p.add(btube([(0, 0, 0.02), (0.03, 0, 0.2)], 0.007, 10), 'chrome')
    p.add(btube([(0.03, 0, 0.2), (0.13, 0, 0.26)], 0.007, 10), 'chrome')
    p.add(bsph(0.012, 12, 8), 'black', T(0.03, 0, 0.2))
    p.add(blathe([(0.012, 0.06), (0.055, 0.0), (0.05, 0.0), (0.008, 0.055), (0.012, 0.06)], 32), 'black', T(0.15, 0, 0.21) @ RY(0.5))
    p.add(bsph(0.018, 12, 8), 'ceramic', T(0.155, 0, 0.215))
desk_lamp()


# ------------------------------------------------------------------ show in Blender, then export
def show():
    sc = bpy.data.scenes.get('AVE_Props') or bpy.data.scenes.new('AVE_Props')
    for o in list(sc.collection.objects): bpy.data.objects.remove(o, do_unlink=True)
    mats = {}
    for n in MATN:
        m = bpy.data.materials.get('ave_' + n) or bpy.data.materials.new('ave_' + n)
        m.diffuse_color = (*COL.get(n, (0.6, 0.6, 0.6)), 1); mats[n] = m
    x = 0.0
    for i, p in enumerate(PROPS):
        verts, faces, fm = [], [], []
        for (a, b, c, m) in p.tris:
            faces.append((len(verts), len(verts) + 1, len(verts) + 2)); verts += [a, b, c]; fm.append(m)
        me = bpy.data.meshes.new('ave_' + p.name); me.from_pydata([tuple(v) for v in verts], [], faces)
        used = sorted(set(fm))
        for u in used: me.materials.append(mats[MATN[u]])
        for f, m in zip(me.polygons, fm): f.material_index = used.index(m)
        ob = bpy.data.objects.new(p.name, me); sc.collection.objects.link(ob)
        ob.location = ((i % 8) * 1.4, (i // 8) * 1.4, 0)
    return sc


def export():
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    tris, index = [], []
    for p in PROPS:
        # Blender Z-up -> engine Y-up: (x, y, z) -> (x, z, -y); x/z centred, base at y = 0
        E = [((a.x, a.z, -a.y), (b.x, b.z, -b.y), (c.x, c.z, -c.y), m) for (a, b, c, m) in p.tris]
        mn = [min(t[k][i] for t in E for k in range(3)) for i in range(3)]; mx = [max(t[k][i] for t in E for k in range(3)) for i in range(3)]
        off = (-(mn[0] + mx[0]) / 2, -mn[1], -(mn[2] + mx[2]) / 2)
        index.append((p.name, p.cat, len(tris), len(E), p.flags))
        for t in E: tris.append(tuple(tuple(t[k][i] + off[i] for i in range(3)) for k in range(3)) + (t[3],))
    d = bytearray(b'ATR1') + struct.pack('<H', len(MATN))
    for n in MATN: d += struct.pack('<B', len(n)) + n.encode() + struct.pack('<HH', 0, 0)
    d += struct.pack('<I', len(tris))
    for t in tris:
        for k in range(3): d += struct.pack('<3f', *t[k])
    d += bytes(24 * len(tris)) + bytes(t[3] for t in tris)
    d += b'PIDX' + struct.pack('<H', len(index))
    for (n, c, s, k, fl) in index: d += struct.pack('<B', len(n)) + n.encode() + struct.pack('<B', len(c)) + c.encode() + struct.pack('<IIB', s, k, fl)
    open(OUT, 'wb').write(d)
    return len(tris), len(d)


show()
nt, nb = export()
print('props %d, triangles %d, %.1f KB -> %s' % (len(PROPS), nt, nb / 1024, OUT))
print('materials', MATN)
