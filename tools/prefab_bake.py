"""AtomicsVoxelEngine — bake source models into resolution-free triangle prefabs (.atri) for the procedural world.

stdlib only. Unlike village_bake.py (fixed 1 cm voxels), the output keeps the triangles, so the engine can
voxelize each prefab at whatever voxel size a world is created with (0.5 - 8 cm).

Sources:
  * GLB buildings / boat from F:\\zaluskia\\assets (parsed with village_bake's reader, same material map)
  * AMS2 ".amesh" trees, bushes and rocks from F:\\zaluskia\\assets\\nature (layout: F:\\zaluskia\\scripts\\amesh.gd)

Output assets/prefabs/<name>.atri, little-endian:
    "ATR1"  u16 materialCount
            per material: u8 nameLen, name bytes (engine material name), u16 maskW, u16 maskH, maskW*maskH bytes
                          (alpha mask 0/1 sampled by UV; 0x0 = opaque)
            u32 triCount, triCount*9 f32 positions (metres, x/z centred, base at y = 0),
            triCount*6 f32 uvs, triCount u8 material index

Usage:  python tools/prefab_bake.py [name ...]
"""
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import village_bake as vb  # noqa: E402  (GLB reader + material map)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'assets', 'prefabs')
NATURE = r'F:\zaluskia\assets\nature'
TEX = os.path.join(NATURE, 'tex')

# (name, kind, source, extra)  kind: glb | amesh.  Leaf material per tree species.
PREFABS = [
    ('longhouse', 'glb', 'longhouse.glb', None), ('barn', 'glb', 'barn.glb', None),
    ('stall', 'glb', 'stall.glb', None), ('well', 'glb', 'well.glb', None), ('boat', 'glb', 'boat.glb', None),
]
TREES = {   # species -> leaf engine material
    'dogwood': 'leaves', 'hawthorn': 'leaves', 'hemlock': 'needles', 'holly': 'leaves', 'linden': 'leaves light',
    'pine': 'needles', 'redbud': 'leaves autumn', 'redmaple': 'leaves autumn', 'riverbirch': 'leaves light',
    'silverbell': 'leaves', 'yellowwood': 'leaves light',
}
for sp in TREES:
    for v in 'ab':
        PREFABS.append((f'tree_{sp}_{v}', 'amesh', f'tree_{sp}_{v}.amesh', TREES[sp]))
for n in ('bush_a', 'bush_b', 'bush_c', 'rock_large', 'rock_medium', 'rock_round', 'stump'):
    PREFABS.append((n, 'amesh', n + '.amesh', 'leaves'))

AMESH_MAT = {'bark': 'bark', 'birchbark': 'birch bark', 'hedge': 'leaves', 'stone': 'rock grey', 'woodend': 'timber'}
MASKED = {'leaves', 'leaves2', 'hedge'}
SKIP = {'grassblade', 'straw', 'fruit'}


# ------------------------------------------------------------------ PNG (8-bit RGB/RGBA, non-interlaced)
def png_read(path):
    d = open(path, 'rb').read()
    assert d[:8] == b'\x89PNG\r\n\x1a\n', path
    o, idat, W = 8, b'', 0
    while o < len(d):
        ln, tag = struct.unpack_from('>I4s', d, o)
        body = d[o + 8:o + 8 + ln]
        if tag == b'IHDR':
            W, H, depth, ctype = struct.unpack_from('>IIBB', body)
            assert depth == 8 and ctype in (2, 6), f'{path}: depth {depth} type {ctype}'
            bpp = 3 if ctype == 2 else 4
        elif tag == b'IDAT':
            idat += body
        o += 12 + ln
    raw = zlib.decompress(idat)
    stride = W * bpp
    out = bytearray(H * stride)
    prev = bytearray(stride)
    p = 0
    for y in range(H):
        f = raw[p]; p += 1
        line = bytearray(raw[p:p + stride]); p += stride
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + b) & 255
            elif f == 3: line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        out[y * stride:(y + 1) * stride] = line
        prev = line
    return W, H, bpp, out


def alpha_mask(tex, size=128):
    path = os.path.join(TEX, tex + '_albedo.png')
    if not os.path.exists(path):
        return 0, 0, b''
    W, H, bpp, px = png_read(path)
    if bpp != 4:
        return 0, 0, b''
    m = bytearray(size * size)
    for y in range(size):
        for x in range(size):
            sx, sy = x * W // size, y * H // size
            m[y * size + x] = 1 if px[(sy * W + sx) * 4 + 3] >= 128 else 0
    return size, size, bytes(m)


# ------------------------------------------------------------------ sources
def read_amesh(path, leaf):
    d = open(path, 'rb').read()
    assert d[:4] == b'AMS2', path
    o = 4
    parts = struct.unpack_from('<I', d, o)[0]; o += 4
    tris = []   # (p0,p1,p2, uv0,uv1,uv2, matname, texname)
    for _ in range(parts):
        ln = struct.unpack_from('<I', d, o)[0]; o += 4
        tex = d[o:o + ln].decode(); o += ln
        nv = struct.unpack_from('<I', d, o)[0]; o += 4
        verts = [struct.unpack_from('<16f', d, o + i * 64) for i in range(nv)]
        o += nv * 64
        ni = struct.unpack_from('<I', d, o)[0]; o += 4
        idx = struct.unpack_from(f'<{ni}i', d, o); o += ni * 4
        if tex in SKIP:
            continue
        mat = leaf if tex in ('leaves', 'leaves2') else AMESH_MAT.get(tex, 'stone')
        for k in range(0, ni - 2, 3):
            a, b, c = verts[idx[k]], verts[idx[k + 1]], verts[idx[k + 2]]
            tris.append((a[0:3], b[0:3], c[0:3], a[6:8], b[6:8], c[6:8], mat, tex))
    return tris


def read_glb(path):
    js, tris = vb.scene_triangles(path)
    return [(a, b, c, (0, 0), (0, 0), (0, 0), m, '') for a, b, c, m in tris]


# ------------------------------------------------------------------ write
def write_atri(path, tris):
    mn = [min(t[k][i] for t in tris for k in range(3)) for i in range(3)]
    mx = [max(t[k][i] for t in tris for k in range(3)) for i in range(3)]
    cx, cz = (mn[0] + mx[0]) / 2, (mn[2] + mx[2]) / 2
    mats, keys = [], {}
    for t in tris:
        key = (t[6], t[7] if t[7] in MASKED else '')
        if key not in keys:
            keys[key] = len(mats); mats.append(key)
    with open(path, 'wb') as f:
        f.write(b'ATR1' + struct.pack('<H', len(mats)))
        for name, tex in mats:
            nb = name.encode()
            mw, mh, mask = alpha_mask(tex) if tex else (0, 0, b'')
            f.write(struct.pack('<B', len(nb)) + nb + struct.pack('<HH', mw, mh) + mask)
        f.write(struct.pack('<I', len(tris)))
        pos = bytearray(); uv = bytearray(); mi = bytearray()
        for t in tris:
            for k in range(3):
                pos += struct.pack('<3f', t[k][0] - cx, t[k][1] - mn[1], t[k][2] - cz)
            for k in range(3, 6):
                uv += struct.pack('<2f', *t[k])
            mi.append(keys[(t[6], t[7] if t[7] in MASKED else '')])
        f.write(pos + uv + mi)
    return mx[0] - mn[0], mx[1] - mn[1], mx[2] - mn[2], len(mats)


def main():
    want = set(sys.argv[1:])
    os.makedirs(OUT, exist_ok=True)
    for name, kind, src, extra in PREFABS:
        if want and name not in want:
            continue
        tris = read_glb(os.path.join(vb.SRC, src)) if kind == 'glb' else read_amesh(os.path.join(NATURE, src), extra)
        sx, sy, sz, nm = write_atri(os.path.join(OUT, name + '.atri'), tris)
        print(f'{name:22s} {len(tris):6d} tris  {sx:6.2f} x {sy:5.2f} x {sz:6.2f} m  {nm} materials')


if __name__ == '__main__':
    main()
