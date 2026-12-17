"""AtomicsVoxelEngine — bake GLB assets into 1 cm voxel prefabs for the village.

stdlib only.  Reads an asset list (tools/village_assets.txt), voxelises each
model at a chosen longest-side size, and writes assets/village/<name>.avp:

    "AVP1"  u16 nx, u16 ny, u16 nz, u16 paletteCount
            paletteCount x (u8 nameLen, name bytes)
            nx*ny*nz bytes: 0 = air, otherwise palette index + 1

Material names are written as engine material names ("thatch", "daub", ...),
so both builds resolve them through their own MATS table.

Also writes docs/village_preview.png: three orthogonal views per prefab.

Usage:  python tools/village_bake.py [--info <file.glb>] [name ...]
"""
import json
import math
import os
import struct
import sys
import zlib
from collections import deque

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS = os.path.join(ROOT, 'assets', 'village')
DOCS = os.path.join(ROOT, 'docs')
SRC = r'F:\zaluskia\assets'

# Asset material slot -> engine material name.  Anything unknown becomes stone.
MAT = {
    'Iron_Wrought': 'timber', 'Wrought iron': 'timber',
    'Stone_Granite': 'granite', 'Stone_Capping': 'granite',
    'Carved limestone trim': 'stone', 'Weathered sandstone': 'stone',
    'Cathedral sandstone - yellow/purple': 'stone', 'Gravestone': 'stone',
    'Oratory stone roof': 'slate', 'Slate roof': 'slate',
    'Thatch_Reed': 'thatch',
    'Wall_Daub': 'daub',
    'Wood_Door': 'timber', 'Wood_Oak': 'timber', 'Wood_Boards': 'timber',
    'Wood_Weathered': 'timber', 'Wood_Hull': 'timber', 'Wood_Tarred': 'timber',
    'Wood_Shingle': 'shingle',
    'Build_Piece': 'stone',
    'Cloth_Madder': 'red fabric', 'Cloth_Undyed': 'tape', 'Cloth_Sail': 'tape',
    'Rope_Hemp': 'thatch',
    'Paint_Shield': 'red fabric', 'Paint_ShieldOchre': 'thatch',
    'Food_Bread': 'cardboard',
    'Ancient glass': 'slate', 'Stained glass blue': 'slate',
    'Stained glass amber': 'slate', 'Stained glass ruby': 'slate',
    'Gravel path': 'gravel',
    'Skin': 'daub', 'Wool': 'tape', 'Leather': 'timber',
    'Material': 'stone',
}
DEFAULT_MAT = 'stone'

# engine material colours, for the preview sheet
COL = {
    'stone': (128, 125, 120), 'granite': (133, 133, 128), 'slate': (56, 61, 69),
    'thatch': (158, 133, 77), 'daub': (199, 184, 153), 'timber': (77, 51, 33),
    'shingle': (112, 82, 56), 'gravel': (140, 133, 115), 'tape': (204, 189, 153),
    'red fabric': (153, 33, 28), 'cardboard': (184, 143, 92), 'steel': (140, 145, 153),
    'grass': (77, 115, 46), 'sand': (204, 184, 133),
}


# ------------------------------------------------------------------ GLB parsing
def load_glb(path):
    data = open(path, 'rb').read()
    magic, ver, total = struct.unpack_from('<4sII', data, 0)
    if magic != b'glTF':
        raise ValueError('not a GLB: ' + path)
    off, js, binc = 12, None, None
    while off < len(data):
        clen, ctype = struct.unpack_from('<II', data, off)
        off += 8
        chunk = data[off:off + clen]
        off += clen
        if ctype == 0x4E4F534A:
            js = json.loads(chunk.decode('utf-8'))
        elif ctype == 0x004E4942:
            binc = chunk
    return js, binc


CT = {5120: ('b', 1), 5121: ('B', 1), 5122: ('h', 2), 5123: ('H', 2), 5125: ('I', 4), 5126: ('f', 4)}
NC = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}


def read_accessor(js, binc, index):
    a = js['accessors'][index]
    n = a['count']
    nc = NC[a['type']]
    fmt, size = CT[a['componentType']]
    out = []
    bv = js['bufferViews'][a['bufferView']]
    base = bv.get('byteOffset', 0) + a.get('byteOffset', 0)
    stride = bv.get('byteStride') or nc * size
    for i in range(n):
        off = base + i * stride
        vals = struct.unpack_from('<' + fmt * nc, binc, off)
        out.append(vals if nc > 1 else vals[0])
    return out


def mat_mul(a, b):
    return [sum(a[r * 4 + k] * b[k * 4 + c] for k in range(4)) for r in range(4) for c in range(4)]


def node_matrix(node):
    if 'matrix' in node:
        m = node['matrix']  # column-major
        return [m[0], m[4], m[8], m[12], m[1], m[5], m[9], m[13], m[2], m[6], m[10], m[14], m[3], m[7], m[11], m[15]]
    t = node.get('translation', [0, 0, 0])
    r = node.get('rotation', [0, 0, 0, 1])
    s = node.get('scale', [1, 1, 1])
    x, y, z, w = r
    rot = [
        1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 0,
        2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w), 0,
        2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y), 0,
        0, 0, 0, 1]
    for c in range(3):
        for r2 in range(3):
            rot[r2 * 4 + c] *= s[c]
    rot[3], rot[7], rot[11] = t[0], t[1], t[2]
    return rot


def xform(m, p):
    x, y, z = p
    return (m[0] * x + m[1] * y + m[2] * z + m[3],
            m[4] * x + m[5] * y + m[6] * z + m[7],
            m[8] * x + m[9] * y + m[10] * z + m[11])


def scene_triangles(path, exclude=(), scene_name=None):
    js, binc = load_glb(path)
    if scene_name:
        scene = next(s for s in js['scenes'] if s.get('name') == scene_name)
    else:
        scene = js['scenes'][js.get('scene', 0)]
    tris = []           # (p0,p1,p2, materialName)
    seen = set()

    def walk(ni, parent):
        node = js['nodes'][ni]
        m = mat_mul(parent, node_matrix(node))
        name = node.get('name', '')
        if name in exclude:
            return
        if 'mesh' in node:
            mesh = js['meshes'][node['mesh']]
            for p in mesh.get('primitives', []):
                if p.get('mode', 4) != 4:
                    continue
                pos = read_accessor(js, binc, p['attributes']['POSITION'])
                idx = read_accessor(js, binc, p['indices']) if 'indices' in p else list(range(len(pos)))
                mi = p.get('material')
                mname = js['materials'][mi].get('name', 'Material') if mi is not None else 'Material'
                eng = MAT.get(mname, DEFAULT_MAT)
                wpos = [xform(m, v) for v in pos]
                for k in range(0, len(idx) - 2, 3):
                    tris.append((wpos[idx[k]], wpos[idx[k + 1]], wpos[idx[k + 2]], eng))
        for c in node.get('children', []):
            walk(c, m)

    ident = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
    for ni in scene['nodes']:
        walk(ni, ident)
    return js, tris


# ------------------------------------------------------------------ voxelise
def voxelise(tris, size_cm, step=0.45):
    mn = [1e30] * 3
    mx = [-1e30] * 3
    for a, b, c, _ in tris:
        for p in (a, b, c):
            for k in range(3):
                if p[k] < mn[k]:
                    mn[k] = p[k]
                if p[k] > mx[k]:
                    mx[k] = p[k]
    ext = max(mx[k] - mn[k] for k in range(3))
    if ext <= 0:
        raise ValueError('degenerate model')
    sc = size_cm / (ext * 100.0)          # metres -> voxels
    n = [int(math.ceil((mx[k] - mn[k]) * 100 * sc)) + 3 for k in range(3)]
    nx, ny, nz = n
    vox = bytearray(nx * ny * nz)

    def to_vox(p):
        return ((p[0] - mn[0]) * 100 * sc + 1.0,
                (p[1] - mn[1]) * 100 * sc + 1.0,
                (p[2] - mn[2]) * 100 * sc + 1.0)

    pal = []
    pal_index = {}
    for a, b, c, mat in tris:
        pi = pal_index.get(mat)
        if pi is None:
            pi = pal_index[mat] = len(pal)
            pal.append(mat)
        A, B, C = to_vox(a), to_vox(b), to_vox(c)
        la = math.dist(A, B); lb = math.dist(B, C); lc = math.dist(C, A)
        k = max(1, int(math.ceil(max(la, lb, lc) / step)))
        for i in range(k + 1):
            u = i / k
            for j in range(k + 1 - i):
                v = j / k
                w = 1 - u - v
                x = A[0] * w + B[0] * u + C[0] * v
                y = A[1] * w + B[1] * u + C[1] * v
                z = A[2] * w + B[2] * u + C[2] * v
                X, Y, Z = int(x), int(y), int(z)
                if 0 <= X < nx and 0 <= Y < ny and 0 <= Z < nz:
                    vox[(Z * ny + Y) * nx + X] = pi + 1

    # outside = everything reachable from the border through empty cells
    outside = bytearray(nx * ny * nz)
    q = deque()

    def seed(X, Y, Z):
        i = (Z * ny + Y) * nx + X
        if vox[i] == 0 and not outside[i]:
            outside[i] = 1
            q.append(i)

    for Z in range(nz):
        for Y in range(ny):
            seed(0, Y, Z); seed(nx - 1, Y, Z)
    for Z in range(nz):
        for X in range(nx):
            seed(X, 0, Z); seed(X, ny - 1, Z)
    for Y in range(ny):
        for X in range(nx):
            seed(X, Y, 0); seed(X, Y, nz - 1)
    while q:
        i = q.popleft()
        X = i % nx
        Y = (i // nx) % ny
        Z = i // (nx * ny)
        if X > 0: seed(X - 1, Y, Z)
        if X < nx - 1: seed(X + 1, Y, Z)
        if Y > 0: seed(X, Y - 1, Z)
        if Y < ny - 1: seed(X, Y + 1, Z)
        if Z > 0: seed(X, Y, Z - 1)
        if Z < nz - 1: seed(X, Y, Z + 1)

    solid = 0
    for i in range(len(vox)):
        if not outside[i]:
            solid += 1

    # interior cells inherited the nearest surface material
    fq = deque()
    for i in range(len(vox)):
        if vox[i]:
            fq.append(i)
    while fq:
        i = fq.popleft()
        X = i % nx
        Y = (i // nx) % ny
        Z = i // (nx * ny)
        m = vox[i]
        for d in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)):
            X2, Y2, Z2 = X + d[0], Y + d[1], Z + d[2]
            if 0 <= X2 < nx and 0 <= Y2 < ny and 0 <= Z2 < nz:
                j = (Z2 * ny + Y2) * nx + X2
                if not outside[j] and vox[j] == 0:
                    vox[j] = m
                    fq.append(j)

    # crop to the solid bounds
    bx = [nx, ny, nz]
    bs = [-1, -1, -1]
    for Z in range(nz):
        for Y in range(ny):
            base = (Z * ny + Y) * nx
            for X in range(nx):
                if vox[base + X]:
                    if X < bx[0]: bx[0] = X
                    if X > bs[0]: bs[0] = X
                    if Y < bx[1]: bx[1] = Y
                    if Y > bs[1]: bs[1] = Y
                    if Z < bx[2]: bx[2] = Z
                    if Z > bs[2]: bs[2] = Z
    if bs[0] < 0:
        raise ValueError('nothing solid after voxelisation')
    out = bytearray()
    for Z in range(bx[2], bs[2] + 1):
        for Y in range(bx[1], bs[1] + 1):
            base = (Z * ny + Y) * nx
            out += vox[base + bx[0]:base + bs[0] + 1]
    dims = (bs[0] - bx[0] + 1, bs[1] - bx[1] + 1, bs[2] - bx[2] + 1)
    return dims, out, pal, solid, (nx, ny, nz)


def write_avp(path, dims, vox, pal):
    with open(path, 'wb') as f:
        f.write(b'AVP1')
        f.write(struct.pack('<HHHH', dims[0], dims[1], dims[2], len(pal)))
        for name in pal:
            b = name.encode('utf-8')
            f.write(struct.pack('<B', len(b)))
            f.write(b)
        f.write(bytes(vox))


# ------------------------------------------------------------------ preview sheet
def png_write(path, W, H, px):
    raw = bytearray()
    for y in range(H):
        raw.append(0)
        raw += px[y * W * 3:(y + 1) * W * 3]
    z = bytearray(b'\x78\x01')
    pos = 0
    while pos < len(raw):
        n = min(65535, len(raw) - pos)
        z.append(1 if pos + n == len(raw) else 0)
        z += struct.pack('<HH', n, n ^ 0xFFFF)
        z += raw[pos:pos + n]
        pos += n
    a, b = 1, 0
    for c in raw:
        a = (a + c) % 65521
        b = (b + a) % 65521
    z += struct.pack('>I', (b << 16) | a)

    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0)))
        f.write(chunk(b'IDAT', bytes(z)))
        f.write(chunk(b'IEND', b''))


def preview(entries, path):
    GAP, BG = 10, (22, 24, 28)
    panels = []
    maxh = 0
    for name, dims, vox, pal in entries:
        nx, ny, nz = dims
        cols = [(COL.get(p, (150, 150, 150))) for p in pal]
        views = []
        for kind in ('front', 'side', 'top'):
            if kind == 'front':
                W, H, span = nx, ny, nz
                pick = lambda px_, py_: next((vox[(z * ny + py_) * nx + px_] for z in range(nz) if vox[(z * ny + py_) * nx + px_]), 0)
                depth = lambda px_, py_: next((z for z in range(nz) if vox[(z * ny + py_) * nx + px_]), nz)
            elif kind == 'side':
                W, H, span = nz, ny, nx
                pick = lambda px_, py_: next((vox[(px_ * ny + py_) * nx + x] for x in range(nx) if vox[(px_ * ny + py_) * nx + x]), 0)
                depth = lambda px_, py_: next((x for x in range(nx) if vox[(px_ * ny + py_) * nx + x]), nx)
            else:
                W, H, span = nx, nz, ny
                pick = lambda px_, py_: next((vox[(py_ * ny + y) * nx + px_] for y in range(ny - 1, -1, -1) if vox[(py_ * ny + y) * nx + px_]), 0)
                depth = lambda px_, py_: next((ny - y for y in range(ny - 1, -1, -1) if vox[(py_ * ny + y) * nx + px_]), ny)
            img = bytearray(W * H * 3)
            for y in range(H):
                for x in range(W):
                    m = pick(x, H - 1 - y)
                    if m:
                        c = cols[m - 1]
                        s = 0.55 + 0.45 * (1 - depth(x, H - 1 - y) / max(1, span))
                        img[(y * W + x) * 3:(y * W + x) * 3 + 3] = bytes((int(c[0] * s), int(c[1] * s), int(c[2] * s)))
                    else:
                        img[(y * W + x) * 3:(y * W + x) * 3 + 3] = bytes(BG)
            views.append((W, H, img))
        panels.append((name, views))
        maxh = max(maxh, max(v[1] for v in views))

    W = sum(sum(v[0] for v in p[1]) + GAP * 3 for p in panels) + GAP
    H = len(panels) * (maxh + GAP) + GAP
    px = bytearray(W * H * 3)
    for i in range(W * H):
        px[i * 3] = BG[0]; px[i * 3 + 1] = BG[1]; px[i * 3 + 2] = BG[2]
    rowY = GAP
    for name, views in panels:
        ox = GAP
        for Wv, Hv, img in views:
            for y in range(Hv):
                dst = ((rowY + y) * W + ox) * 3
                px[dst:dst + Wv * 3] = img[y * Wv * 3:(y + 1) * Wv * 3]
            ox += Wv + GAP // 2
        rowY += maxh + GAP
    png_write(path, W, H, px)


# ------------------------------------------------------------------ main
def load_asset_list():
    out = []
    for line in open(os.path.join(ROOT, 'tools', 'village_assets.txt'), encoding='utf-8'):
        line = line.split('#', 1)[0].strip()
        if not line:
            continue
        p = line.split()
        name, glb, size = p[0], p[1], int(p[2])
        excl, scene = set(), None
        for extra in p[3:]:
            if extra.startswith('exclude='):
                excl |= set(extra[len('exclude='):].split('|'))
            elif extra.startswith('scene='):
                scene = extra[len('scene='):]
        out.append((name, glb, size, excl, scene))
    return out


def main():
    args = sys.argv[1:]
    if args and args[0] == '--info':
        js, tris = scene_triangles(os.path.join(SRC, args[1]))
        print('tris', len(tris), 'materials', sorted({t[3] for t in tris}))
        return
    os.makedirs(ASSETS, exist_ok=True)
    want = set(args)
    entries = []
    for name, glb, size, excl, scene in load_asset_list():
        if want and name not in want:
            continue
        js, tris = scene_triangles(os.path.join(SRC, glb), excl, scene)
        dims, vox, pal, solid, raw = voxelise(tris, size)
        write_avp(os.path.join(ASSETS, name + '.avp'), dims, vox, pal)
        entries.append((name, dims, vox, pal))
        used = {}
        for v in set(vox):
            if v:
                used[pal[v - 1]] = used.get(pal[v - 1], 0) + vox.count(v)
        print(f'{name:11s} {glb:18s} {size:3d}cm  {dims[0]}x{dims[1]}x{dims[2]}  '
              f'{solid:7d} vox  raw {raw[0]}x{raw[1]}x{raw[2]}  materials: ' +
              ', '.join(f'{k} {v}' for k, v in sorted(used.items(), key=lambda kv: -kv[1])))
    if entries:
        os.makedirs(DOCS, exist_ok=True)
        preview(entries, os.path.join(DOCS, 'village_preview.png'))
        print('wrote docs/village_preview.png')


if __name__ == '__main__':
    main()
