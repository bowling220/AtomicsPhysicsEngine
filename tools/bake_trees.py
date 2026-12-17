"""Bakes the plants of Mossbrook into assets/beach/trees.bin.

Two sources: the models of GrokScene (Poly Haven trees, Geo-Scatter plants), taken out of Unreal as FBX and turned into arrays by
tools/grok_export/*.py, and the leaf-card trees of F:\\zaluskia\\assets\\nature (.amesh).
A GrokScene tree has up to 400,000 triangles. Here its leaves are split into flat clusters; each cluster is painted, real needles and
all, onto one card. A few hundred triangles then look like the whole tree.

File, little-endian, in 16-byte units up to the pictures:
  [0]         magic 1349, meshes, pictures, where the pictures start
  [1..96]     per mesh: first vertex, vertices, height (m), radius (m). Mesh = species * 3 + detail (0 near, 1 middle, 2 one flat picture)
  [97..160]   per picture: first texel, edge length, sizes it is stored in, 0. Each size is half the one before
  [161..]     per vertex two: (x, y, z, u), (normal packed in two numbers, v, picture + openness)
  then RGBA8 texels
Needs numpy, scipy and Pillow.  Usage: python tools/bake_trees.py [names of species to look at only]
"""
import multiprocessing, os, struct, sys
import numpy as np
from PIL import Image
from scipy.spatial import cKDTree

NAT = r'F:\zaluskia\assets\nature'; GROK = r'F:\GrokExport\out'; HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(HERE, 'assets', 'beach', 'trees.bin'); PREVIEW = os.path.join(os.environ.get('TEMP', '.'), 'trees_preview.png')
T = 'SM_PH_'
# name, scale, cards near, cards middle, atlas size, pixels per card, trunk picture
SPECIES = [
    (T + 'fir_tree_01_a', 1, 205, 44, 2048, 128, 'bark'), (T + 'fir_tree_01_b', 1, 205, 44, 2048, 128, 'bark'), (T + 'fir_tree_01_c', 1, 205, 44, 2048, 128, 'bark'),
    (T + 'tree_small_02', 1.5, 205, 44, 2048, 128, 'bark2'), (T + 'fir_sapling_medium_a', 1, 205, 44, 2048, 128, 'bark'), (T + 'fir_sapling_medium_c', 1, 205, 44, 2048, 128, 'bark'),
    ('nat:tree_linden_a', 1.7, 0, 0, 0, 0, ''), ('nat:tree_riverbirch_a', 1.7, 0, 0, 0, 0, ''),
    (T + 'dead_tree_trunk_02', 1.2, 0, 0, 0, 0, 'deadwood'), (T + 'tree_stump_01', 1, 0, 0, 0, 0, 'stump'),
    ('SM_Deciduous_bush_A_1', 1.2, 50, 14, 1024, 128, ''), ('SM_Deciduous_bush_A_3', 1.2, 50, 14, 1024, 128, ''), ('SM_Forest_ferns_A_01', 1.6, 44, 11, 1024, 128, ''), ('SM_Forest_ferns_B_01', 1.5, 36, 12, 1024, 128, ''), ('SM_Forest_young_A_01', 1.1, 20, 8, 1024, 128, ''),
    ('SM_Grass_Wild_Clump_01', 1, 24, 6, 1024, 128, ''), ('SM_Grass_Wild_Clump_02', 1, 22, 6, 1024, 128, ''), ('SM_Grass_Clump_02', 1.3, 18, 5, 1024, 128, ''), ('SM_Grass_Clump_03', 1.3, 18, 5, 1024, 128, ''),
    ('SM_Clovers_01', 1.2, 12, 4, 512, 128, ''), ('SM_Daisies', 1.1, 12, 4, 512, 128, ''), ('SM_Dandelion_01', 1, 12, 4, 512, 128, ''), ('SM_Red_poppy_01', 1, 12, 4, 512, 128, ''), ('SM_Forest_dead_leaves_01', 1.6, 6, 2, 512, 128, ''),
    ('palm:tall', 1, 17, 11, 1024, 0, ''), ('palm:young', 1, 11, 8, 1024, 0, '')]
NATPIC = {'leaves': 1024, 'leaves2': 1024, 'hedge': 512, 'bark': 512, 'birchbark': 512}
# what a GrokScene material is painted with: a picture, or a plain colour
MAT = {'clover': '_gs_pl1_img_036', 'flowers01petal': (235, 235, 228), 'flowers01pollen': (222, 170, 30), 'gsstem': (70, 98, 34), 'dandelion01leaves': '_gs_pl1_img_041', 'dandelion01pollen': (215, 180, 60), 'headwhite': (225, 225, 220),
       'barkbush': (84, 66, 48), 'deciduousbush': '_gs_pl1_img_016', 'deadleaves': '_gs_pl1_img_211', 'ferns': '_gs_pl1_img_003', 'youngaleaves': '_gs_pl1_img_022', 'youngstem': '_gs_pl1_img_080', 'grass01': '_gs_pl1_img_002', 'grass06': '_gs_pl1_img_001',
       'poppyred': '_gs_pl1_img_006', 'poppypollenbase': (40, 44, 30), 'poppypollen': (28, 24, 26), 'saplingmediumbranches': 'fir_sapling_medium_branches_diff_2k', 'saplingmediumtwigs': 'fir_sapling_medium_twigs_diff_2k', 'firtree01twig': 'fir_tree_01_twig_diff_2k',
       'firtree01dead': 'fir_tree_01_bark_diff_2k', 'small02branches': 'tree_small_02_branch_diff_2k', 'small02leaves': 'tree_small_02_leaves_diff_2k', 'M_GrokBark': 'fir_tree_01_bark_diff_2k'}
cache = {}


def image(path):
    if path not in cache: cache[path] = np.asarray(Image.open(path).convert('RGBA')).astype(np.float32) / 255
    return cache[path]


def bleed(c, w):
    """colour runs out under the transparent parts, so the edges of small copies do not go dark"""
    n = w.copy(); s = c * w; r = 1
    while r < c.shape[0] // 6:
        for ax in (0, 1): s = s + np.roll(s, r, ax) * .5 + np.roll(s, -r, ax) * .5; n = n + np.roll(n, r, ax) * .5 + np.roll(n, -r, ax) * .5
        r *= 2
    return np.where(w > .5, c, s / np.maximum(n, 1e-6))


def half(a): return (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2]) / 4


def natpic(name, size):
    a = np.asarray(Image.open(os.path.join(NAT, 'tex', name + '_albedo.png')).convert('RGBA')).astype(np.float32) / 255
    while a.shape[0] > size: a = half(a)
    if name.startswith('leaves'): a = np.concatenate([bleed(a[..., :3], a[..., 3:]), a[..., 3:]], 2)
    return a


def levels(a, stop=4):
    out = [a]; cover = (a[..., 3] > .5).mean()
    while a.shape[0] > stop:
        a = half(a); b = a.copy()
        if 0 < cover < 1:                       # keep the share that passes the alpha test, or far trees go bald
            lo, hi = 1.0, 8.0
            for _ in range(14):
                k = (lo + hi) / 2
                if (a[..., 3] * k > .5).mean() < cover: lo = k
                else: hi = k
            b[..., 3] = np.clip(a[..., 3] * hi, 0, 1)
        out.append(b)
    return out


def paintOf(mats, names, uv, ti):
    """colour and whether there is something, for points (uv) on triangles ti"""
    col = np.zeros((len(ti), 4), np.float32)
    for k, n in enumerate(names):
        s = mats[ti] == k
        if not s.any(): continue
        what = next(v for key, v in MAT.items() if key in str(n))
        if isinstance(what, str):
            im = image(os.path.join(GROK, what + '.png')); h, w = im.shape[:2]; c = im[(uv[s, 1] * h).astype(int) % h, (uv[s, 0] * w).astype(int) % w]
            if 'diff' in what: c = np.concatenate([c[:, :3], (c[:, :3].sum(1, keepdims=True) > .06).astype(np.float32)], 1)
            if 'grass01' in str(n): c = c * np.array([.86, .92, .9, 1], np.float32)
        else: c = np.tile(np.array([*what, 255], np.float32) / 255, (s.sum(), 1))
        col[s] = c
    return col


def clusters(c, w, k, flat, seed=2):
    """split points c (weights w) into k groups that are small and flat"""
    rng = np.random.default_rng(seed); pick = rng.choice(len(c), min(len(c), 60000), p=w / w.sum()); q = c[pick]; m = q[rng.choice(len(q), min(k, len(q)), replace=False)]; n = None
    for it in range(26):
        _, near = cKDTree(m).query(q, min(8, len(m))); near = near.reshape(len(q), -1); d = q[:, None] - m[near]; cost = (d ** 2).sum(2)
        if it > 8: cost += flat * (d * n[near]).sum(2) ** 2
        a = near[np.arange(len(q)), cost.argmin(1)]; cnt = np.bincount(a, minlength=len(m)); n = np.zeros_like(m)
        for i in range(len(m)):
            if cnt[i] < 3: m[i] = q[rng.integers(len(q))]; n[i] = (0, 1, 0); continue
            p = q[a == i]; m[i] = p.mean(0); n[i] = np.linalg.eigh(np.cov((p - m[i]).T) + np.eye(3) * 1e-9)[1][:, 0]
    _, near = cKDTree(m).query(c, min(8, len(m))); near = near.reshape(len(c), -1); d = c[:, None] - m[near]; return near[np.arange(len(c)), ((d ** 2).sum(2) + flat * (d * n[near]).sum(2) ** 2).argmin(1)], m, n


def octa(n):
    s = np.abs(n).sum(1, keepdims=True); p = n[:, [0, 2]] / s; low = n[:, 1:2] < 0; return np.where(low, (1 - np.abs(p[:, ::-1])) * np.where(p >= 0, 1, -1), p)   # octahedron, y up


def packv(p, n, uv, lay, open_):
    n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-6); return np.concatenate([p, uv[:, :1], octa(n), uv[:, 1:2], (lay + np.clip(open_, .02, .98)).reshape(-1, 1)], 1).astype('<f4')


def opening(p, H, R):                           # how much sky a point in the crown sees: little deep inside and low down
    r = np.linalg.norm(p[:, [0, 2]], axis=1) / R; return np.clip(.30 + .55 * r + .30 * np.clip(p[:, 1] / H, 0, 1) ** 2, 0, 1)


def cards(v, mats, names, k, tile, atlas, first, lay, H, R, plant, upright=False):
    """paint the triangles v onto k cards in atlas (from tile number `first`); gives the card vertices"""
    t = v.reshape(-1, 3, 8); area = np.linalg.norm(np.cross(t[:, 1, :3] - t[:, 0, :3], t[:, 2, :3] - t[:, 0, :3]), axis=1) / 2 + 1e-9; c = t[:, :, :3].mean(1); lab, _, _ = clusters(c * (np.array([1, .12, 1]) if upright else 1), area, k, 0.0 if upright else 5.0); per = atlas.shape[0] // tile; out = []; rng = np.random.default_rng(5); ss = 2 * tile
    for i in range(k):
        s = np.flatnonzero(lab == i)
        if len(s) == 0: continue
        pt = t[s][:, :, :3].reshape(-1, 3); m = (c[s] * area[s, None]).sum(0) / area[s].sum(); W = np.repeat(area[s], 3); d = pt - m; ev, ax = np.linalg.eigh((d * W[:, None]).T @ d / W.sum() + np.eye(3) * 1e-12); n, e1 = ax[:, 0], ax[:, 2]
        if abs(e1[1]) > .05: e1 = e1 * np.sign(e1[1])
        e2 = np.cross(n, e1); outward = m * (1, 0, 1) + (0, .35 * R if not plant else .5 * H, 0)
        if n @ outward < 0: n, e2 = -n, -e2
        a, b = d @ e1, d @ e2; lo, hi = np.array([a.min(), b.min()]), np.array([a.max(), b.max()]); pad = (hi - lo) * .5 * (2.5 / tile) + 1e-4; lo, hi = lo - pad, hi + pad; mm = (hi - lo) / ss
        cntp = np.minimum(4000, np.maximum(2, area[s] / (mm[0] * mm[1]) * 5)).astype(int); rep = np.repeat(s, cntp); r = rng.random((len(rep), 2)); f = r.sum(1) > 1; r[f] = 1 - r[f]; w = np.stack([1 - r.sum(1), r[:, 0], r[:, 1]], 1)[:, :, None]; q = (t[rep] * w).sum(1); col = paintOf(mats, names, q[:, 6:8], rep); ok = col[:, 3] > .5; q, col = q[ok], col[ok]
        g = q[:, :3] - m; z = g @ n; o = np.argsort(z); x = ((g @ e1 - lo[0]) / mm[0]).astype(int)[o].clip(0, ss - 1); y = ((g @ e2 - lo[1]) / mm[1]).astype(int)[o].clip(0, ss - 1); pic = np.zeros((ss, ss, 4), np.float32)
        shade = .84 + .16 * np.clip((z[o] - z.min()) / max(np.ptp(z), 1e-6), 0, 1) if len(z) else 1; pic[y, x, :3] = col[o, :3] * np.reshape(shade, (-1, 1)); pic[y, x, 3] = 1; w = pic[..., 3:]; al = half(w); c3 = half(pic[..., :3] * w) / np.maximum(al, 1e-6); c3 = bleed(c3, (al > 0).astype(np.float32)); tx, ty = (first + i) % per, (first + i) // per
        atlas[ty * tile:(ty + 1) * tile, tx * tile:(tx + 1) * tile] = np.concatenate([c3, np.clip(al * 1.5, 0, 1)], 2)
        P = lambda u, w_: m + e1 * (lo[0] + (hi[0] - lo[0]) * u) + e2 * (lo[1] + (hi[1] - lo[1]) * w_); quad = [(0, 0), (1, 0), (1, 1), (0, 0), (1, 1), (0, 1)]; p = np.array([P(*q_) for q_ in quad]); U = np.array([((tx + .004 + .992 * q_[0]) / per, (ty + .004 + .992 * q_[1]) / per) for q_ in quad])
        round_ = p - np.array([0, H * .42 if not plant else -H * .4, 0]); round_ = round_ / np.array([R, H * .5, R]); round_ /= np.maximum(np.linalg.norm(round_, axis=1, keepdims=True), 1e-6); nn = round_ * .75 + n * .45 + np.array([0, .15 if not plant else .8, 0]); out.append(packv(p, nn, U, lay, opening(p, H, R) if not plant else .45 + .55 * np.clip(p[:, 1] / H, 0, 1)))
    return np.concatenate(out)


def sprite(P, C, H, R, size=512):
    """the plant from the side, from points on it; the nearest one stays"""
    img = np.zeros((size, size, 4), np.float32); o = np.argsort(P[:, 2]); P, C = P[o], C[o]; x = ((P[:, 0] / R * .5 + .5) * size).astype(int).clip(0, size - 1); y = ((1 - P[:, 1] / H) * size).astype(int).clip(0, size - 1); img[y, x, :3] = C; img[y, x, 3] = 1; img[..., :3] = bleed(img[..., :3], img[..., 3:]); return img


def scatter(v, colour, H, R, size=512, per=4):
    t = v.reshape(-1, 3, 8); area = np.linalg.norm(np.cross(t[:, 1, :3] - t[:, 0, :3], t[:, 2, :3] - t[:, 0, :3]), axis=1) / 2; rng = np.random.default_rng(1); n = np.clip(area / (max(H, R) / size) ** 2 * per, 1, 3000).astype(int); k = np.repeat(np.arange(len(t)), n); r = rng.random((len(k), 2)); f = r.sum(1) > 1; r[f] = 1 - r[f]
    w = np.stack([1 - r.sum(1), r[:, 0], r[:, 1]], 1)[:, :, None]; q = (t[k] * w).sum(1); c = colour(q[:, 6:8], k); ok = c[:, 3] > .5; return q[ok, :3], c[ok, :3]


def amesh(name):
    d = open(os.path.join(NAT, name + '.amesh'), 'rb').read(); o = 8; out = []
    assert d[:4] == b'AMS2'
    for _ in range(struct.unpack_from('<I', d, 4)[0]):
        n = struct.unpack_from('<I', d, o)[0]; tex = d[o + 4:o + 4 + n].decode(); o += 4 + n; nv = struct.unpack_from('<I', d, o)[0]; v = np.frombuffer(d, '<f4', nv * 16, o + 4).reshape(-1, 16); o += 4 + nv * 64; ni = struct.unpack_from('<I', d, o)[0]; ix = np.frombuffer(d, '<i4', ni, o + 4); o += 4 + ni * 4; out.append((list(NATPIC).index(tex), v[ix[:ni // 3 * 3]]))
    return out


def wood(name, size):
    a = image(os.path.join(GROK, name + '.png')).copy(); a[..., 3] = 1
    while a.shape[0] > size: a = half(a)
    return a


pics = [natpic(n, s) for n, s in NATPIC.items()]; WOOD = {'bark': 5, 'bark2': 6, 'deadwood': 7, 'stump': 8}; pics += [wood('fir_tree_01_bark_diff_2k', 1024) * np.array([1.25, 1.2, 1.1, 1], np.float32), wood('tree_small_02_branch_diff_2k', 1024), wood('dead_tree_trunk_02_diff_2k', 1024), wood('tree_stump_01_diff_2k', 1024)]
BASE = len(pics)      # pictures every plant shares; its own ones follow and are numbered from here, whichever plant it is


def make(spec):
    """one plant: near and middle mesh, flat picture, height, radius, its own pictures, a preview. Kept in a cache"""
    import hashlib, pickle
    name, scale, k0, k1, size, tile, tw = spec; del pics[BASE:]; trunk = os.path.join(GROK, name + '_trunk0.npz'); key = hashlib.md5((repr(spec) + CODE + ('' if 'sapling' not in name else str(os.path.getsize(trunk)))).encode()).hexdigest()[:12]; kept = os.path.join(GROK, '..', 'cache'); os.makedirs(kept, exist_ok=True); kept = os.path.join(kept, key)
    if os.path.exists(kept): return pickle.load(open(kept, 'rb'))
    got = build(*spec); pickle.dump(got, open(kept + '.part', 'wb')); os.replace(kept + '.part', kept); return got


def frondpic(size, seed):
    """a palm leaf seen from above: the rib along the middle, narrow leaflets to both sides, swept towards the tip (right)"""
    from PIL import ImageDraw
    rng = np.random.default_rng(seed); S = size * 2; im = Image.new('RGBA', (S, S), (74, 112, 30, 0)); d = ImageDraw.Draw(im)
    for side in (-1, 1):
        n = 62
        for i in rng.permutation(n):
            u = .07 + .90 * (i + rng.uniform(-.25, .25)) / n; long_ = .47 * min(1, (u / .22) ** .7) * (1 - max(0, (u - .45) / .55) ** 2.2 * .80) * rng.uniform(.90, 1.04); sweep = .07 + .05 * u + rng.uniform(-.012, .012); w = .0062 * rng.uniform(.8, 1.15); x0, y0 = u * .93 + .01, .5
            pts = [(x0 + sweep * t ** 1.5, y0 + side * long_ * t) for t in np.linspace(0, 1, 9)]; wide = [w * (1 - t ** 2.2) * (.55 + .45 * min(1, t * 6)) for t in np.linspace(0, 1, 9)]
            old = rng.random() < .10; a = np.array([104, 138, 44]) if not old else np.array([158, 146, 70]); a = a * rng.uniform(.72, 1.15); b = a * np.array([1.18, 1.10, .95])
            up = [(p[0] - q, p[1]) for p, q in zip(pts, wide)]; dn = [(p[0] + q, p[1]) for p, q in zip(pts, wide)]
            d.polygon([(x * S, y * S) for x, y in up + dn[::-1]], fill=(*a.clip(0, 255).astype(int), 255)); d.polygon([(x * S, y * S) for x, y in up + pts[::-1]], fill=(*b.clip(0, 255).astype(int), 255))
    d.polygon([(0, .488 * S), (S * .97, .498 * S), (S * .97, .502 * S), (0, .512 * S)], fill=(168, 160, 74, 255)); d.polygon([(0, .488 * S), (S * .97, .498 * S), (S * .97, .5 * S), (0, .5 * S)], fill=(190, 182, 92, 255))
    a = np.asarray(im).astype(np.float32) / 255; w = a[..., 3:]; al = half(w); c = half(a[..., :3] * w) / np.maximum(al, 1e-6); return np.concatenate([bleed(c, (al > .3).astype(np.float32)), al], 2)


def palmbark(size, seed):
    """rings left by fallen leaves, fibres between them. It repeats in both directions"""
    rng = np.random.default_rng(seed); y, x = np.mgrid[0:size, 0:size] / size; wave = sum(np.sin(2 * np.pi * (k * x + rng.random())) * a for k, a in ((1, .010), (2, .008), (5, .004))); ring = (y + wave) * 9 % 1; cell = ((y + wave) * 9).astype(int) % 9; tone = rng.uniform(.82, 1.12, 9)[cell]
    noise = rng.random((size, size)); fib = sum(np.roll(noise, k, 0) for k in range(24)) / 24; fib = (fib - .5) * 2.2; fine = (sum(np.roll(noise, k, 1) for k in range(6)) / 6 - .5); v = tone * (.80 + .34 * np.clip(ring * 1.25, 0, 1)) * (1 - .55 * np.exp(-((ring - .97) / .035) ** 2)) + fib * .35 + fine * .25
    return np.concatenate([np.clip(np.array([.52, .46, .385])[None, None] * v[..., None], 0, 1), np.ones((size, size, 1))], 2).astype(np.float32)


def palm(name, k0, k1, size):
    """a coconut palm from its own measures: a leaning trunk and a crown of arched leaves"""
    tall = name.endswith('tall'); rng = np.random.default_rng(11 if tall else 12); Ht, lean, L = (6.6, 1.7, 3.5) if tall else (2.3, .35, 2.5); lay = len(pics); pics.append(frondpic(size, 3)); pics.append(palmbark(512, 4)); top = np.array([lean, Ht, .12])
    def axis(t): return np.array([lean * (1.25 * t ** 1.7 - .25 * t ** 4), Ht * t, .12 * t])
    def thick(t): return (.125 + .035 * (1 - t) + .15 * np.exp(-t * Ht / .28)) * (1 if tall else .8)
    def trunk(rings, sides):
        out = []; T = np.linspace(0, 1, rings + 1) ** 1.25; P = np.zeros((rings + 1, sides + 1, 8))
        for i, t in enumerate(T):
            for j in range(sides + 1): a = 2 * np.pi * j / sides; n = np.array([np.cos(a), 0, np.sin(a)]); P[i, j] = [*(axis(t) + n * thick(t)), *n, j / sides * 1.0, t * Ht / 1.5]
        for i in range(rings):
            for j in range(sides): out += [P[i, j], P[i + 1, j], P[i + 1, j + 1], P[i, j], P[i + 1, j + 1], P[i, j + 1]]
        q = np.array(out, np.float32); return packv(q[:, :3], q[:, 3:6], q[:, 6:8], lay + 1, np.clip(.95 - .45 * (q[:, 1] / Ht) ** 4, 0, 1))
    def crown(n, seg):
        out = []; r2 = np.random.default_rng(21)
        for i in range(n):
            az = i * 2.39996 + r2.uniform(-.2, .2); lift = 1.20 - 1.55 * (i + .5) / n + r2.uniform(-.08, .08); l = L * r2.uniform(.88, 1.05); droop = 1.25 + .35 * r2.random(); f = np.array([np.cos(az), 0, np.sin(az)]); side = np.array([-f[2], 0, f[0]]); roll = r2.uniform(-.35, .35); pos = top + np.array([0, .04, 0]) + f * .05; pts = []; e = lift
            for k in range(seg + 1):
                t = k / seg; e = lift - droop * t ** 1.35; d = f * np.cos(e) + np.array([0, np.sin(e), 0]); nrm = -f * np.sin(e) + np.array([0, np.cos(e), 0])
                if k: pos = pos + d * l / seg
                pts.append((pos.copy(), d, nrm, t))
            for k in range(seg):
                for sd in (-1, 1):
                    q = []
                    for p, d, nrm, t in (pts[k], pts[k + 1]):
                        s1 = side * np.cos(roll * t) + nrm * np.sin(roll * t); w = .62 * l / 3.5; hang = .34 + .30 * t; edge = p + sd * s1 * w * np.cos(hang) - nrm * w * np.sin(hang); nn = nrm * .9 + sd * s1 * .45 + np.array([0, .25, 0]); q.append(((p, nn, (.004 + .992 * t, .5)), (edge, nn, (.004 + .992 * t, .5 + sd * .496))))
                    (a, b), (c, d_) = q
                    for x in (a, b, d_, a, d_, c): out.append([*x[0], *x[1], *x[2]])
        q = np.array(out, np.float32); rr = np.linalg.norm(q[:, :3] - top, axis=1) / L; return packv(q[:, :3], q[:, 3:6], q[:, 6:8], lay, np.clip(.42 + .50 * rr + .12 * (q[:, 1] - Ht), 0, 1))
    m0, m1 = np.concatenate([trunk(14, 10), crown(k0, 7)]), np.concatenate([trunk(5, 5), crown(k1, 3)]); m0, m1 = m0.astype('<f4'), m1.astype('<f4'); H, R = float(m0[:, 1].max()), float(np.abs(m0[:, [0, 2]]).max()); return m0, m1, H, R


def build(name, scale, k0, k1, size, tile, tw):
    if name.startswith('palm:'):
        m0, m1, H, R = palm(name, k0, k1, size); w = np.zeros((len(m0), 8), np.float32); w[:, :3] = m0[:, :3]; w[:, 6] = m0[:, 3]; w[:, 7] = m0[:, 6]; ly = np.floor(m0[::3, 7]).astype(int)
        def paint(uv, k):
            c = np.zeros((len(k), 4), np.float32)
            for l in np.unique(ly): s = ly[k] == l; im = pics[l]; z = im.shape[0]; c[s] = im[(uv[s, 1] * z).astype(int) % z, (uv[s, 0] * z).astype(int) % z]
            return c
        a, b = scatter(w, paint, H, R); P, C = [a], [b]
    elif name.startswith('nat:'):
        near, far = amesh(name[4:]), amesh(name[4:] + '_far'); p = np.concatenate([v for _, v in near]); H, R = float(p[:, 1].max()) * scale, float(np.abs(p[:, [0, 2]]).max()) * scale; P, C = [], []
        def vp(parts):
            return np.concatenate([packv(v[:, :3] * scale, v[:, 3:6], v[:, 6:8], lay, v[:, 12] * (.45 + .55 * opening(v[:, :3] * scale, H, R))) for lay, v in parts])
        for lay, v in near:
            im = pics[lay]; s = im.shape[0]; w = v[:, :8].copy(); w[:, :3] *= scale; a, b = scatter(w, lambda uv, k, im=im, s=s: im[(uv[:, 1] * s).astype(int) % s, (uv[:, 0] * s).astype(int) % s], H, R); P.append(a); C.append(b)
        m0, m1 = vp(near), vp(far)
    else:
        has = os.path.exists(os.path.join(GROK, name + '_trunk0.npz')); d = np.load(os.path.join(GROK, name + '.npz'), allow_pickle=True); v, mats, names = d['v'] * np.array([scale] * 3 + [1] * 5, np.float32), d['mat'], d['names']; tall = scale > 0 and name.startswith(T) and k0 > 0
        if not name.startswith(T): mid = (v[:, :3].min(0) + v[:, :3].max(0)) / 2; v[:, 0] -= mid[0]; v[:, 2] -= mid[2]; v[:, 1] -= 0 if name != 'SM_Daisies' else v[:, 1].min()
        H = float(v[:, 1].max()); R = float(np.abs(v[:, [0, 2]]).max()); P, C = [], []; m0, m1 = [], []
        if has:
            for l, m in ((0, m0), (1, m1)):
                q = np.load(os.path.join(GROK, f'{name}_trunk{l}.npz'))['v'].copy(); q[:, :3] *= scale; uv = q[:, 6:8]
                if tall:                    # bark goes round the trunk: angle and height, without a jump where the angle starts again
                    an = np.arctan2(q[:, 2], q[:, 0]).reshape(-1, 3) / (2 * np.pi); an = np.where(np.ptp(an, 1)[:, None] > .5, an % 1, an).reshape(-1); uv = np.stack([an * 2, q[:, 1] / 1.6], 1)
                m.append(packv(q[:, :3], q[:, 3:6], uv, WOOD[tw], np.clip(.35 + .5 * np.clip(q[:, 1] / 2.5, 0, 1), 0, 1) if tall else np.full(len(q), .8)))
                if l == 0: im = pics[WOOD[tw]]; s = im.shape[0]; qq = np.concatenate([q[:, :6], uv], 1); a, b = scatter(qq, lambda u, k: im[(u[:, 1] * s).astype(int) % s, (u[:, 0] * s).astype(int) % s], H, R); P.append(a); C.append(b)
        if k0:
            trunkm = {'fir_tree_01_a': 'M_GrokBark_1', 'fir_tree_01_b': 'M_GrokBark_1', 'fir_tree_01_c': 'M_GrokBark_3', 'tree_small_02': 'M_GrokBark', 'fir_sapling_medium_a': 'MI_firsaplingmediumbranches', 'fir_sapling_medium_c': 'MI_firsaplingmediumbranches'}.get(name[6:]); keep = np.array([n != trunkm for n in names])[mats] if has else np.ones(len(mats), bool)
            v = v.reshape(-1, 24)[keep].reshape(-1, 8); mats = mats[keep]; atlas = np.zeros((size, size, 4), np.float32); lay = len(pics); pics.append(atlas); plant = not tall; upright = any(x in name for x in ('Grass', 'Dais', 'Dande', 'poppy', 'young', 'Clover'))
            m0.append(cards(v, mats, names, k0, tile, atlas, 0, lay, H, R, plant, upright)); m1.append(cards(v, mats, names, k1, tile, atlas, k0, lay, H, R, plant, upright)); a, b = scatter(v, lambda uv, k: paintOf(mats, names, uv, k), H, R); P.append(a); C.append(b)
        m0, m1 = np.concatenate(m0), np.concatenate(m1)
    quad = np.zeros((0, 8), '<f4')
    if H > 3:
        pics.append(sprite(np.concatenate(P), np.concatenate(C), H, R)); lay = len(pics) - 1; quad = np.array([[-R, 0, 0, 0, 0, 0, 1, lay + .9], [R, 0, 0, 1, 0, 0, 1, lay + .9], [R, H, 0, 1, 0, 0, 0, lay + .9], [-R, 0, 0, 0, 0, 0, 1, lay + .9], [R, H, 0, 1, 0, 0, 0, lay + .9], [-R, H, 0, 0, 0, 0, 0, lay + .9]], '<f4')
    print(f'{name:28s} {H:5.2f} m high, {R:4.2f} m wide, triangles {len(m0) // 3}, {len(m1) // 3}, {len(quad) // 3}', flush=True)
    row = [sprite(np.concatenate(P), np.concatenate(C), H, R)]   # preview: the real thing beside its cards
    for m in (m0, m1):
        w = np.zeros((len(m), 8), np.float32); w[:, :3] = m[:, :3]; w[:, 6] = m[:, 3]; w[:, 7] = m[:, 6]; ly = np.floor(m[::3, 7]).astype(int)
        def look(uv, k):
            c = np.zeros((len(k), 4), np.float32)
            for l in np.unique(ly): s = ly[k] == l; im = pics[l]; z = im.shape[0]; c[s] = im[(uv[s, 1] * z).astype(int) % z, (uv[s, 0] * z).astype(int) % z]
            return c
        row.append(sprite(*scatter(w, look, H, R), H, R))
    return m0.astype('<f4'), m1.astype('<f4'), quad.astype('<f4'), H, R, pics[BASE:], np.concatenate(row, 1)


CODE = open(os.path.abspath(__file__), encoding='utf-8').read().split('SPECIES = [')[0][-200:] + '3'   # change the number when the code above changes
if __name__ == '__main__':
    only = sys.argv[1:]; todo = [s for s in SPECIES if not only or any(o in s[0] for o in only)]
    with multiprocessing.Pool(3) as pool: made = pool.map(make, todo, 1)
    table, verts, first, shots = [], [], 0, []
    for m0, m1, quad, H, R, own, row in made:
        for m in (m0, m1, quad): m[:, 7] += np.where(m[:, 7] >= BASE, len(pics) - BASE, 0); table.append((first, len(m), H, R)); first += len(m); verts.append(m)
        pics.extend(own); shots.append(row)
    n = len(shots); cols = 3; sheet = np.ones((((n + cols - 1) // cols) * 512, cols * 1536, 3), np.float32) * np.array([.55, .66, .80], np.float32)
    for i, s in enumerate(shots): y, x = i // cols * 512, i % cols * 1536; sheet[y:y + 512, x:x + 1536] = np.where(s[..., 3:] > .5, s[..., :3], sheet[y:y + 512, x:x + 1536])
    Image.fromarray((np.clip(sheet, 0, 1) * 255).astype(np.uint8)).save(PREVIEW); print(PREVIEW)
    if only: sys.exit()
    assert len(table) <= 96 and len(pics) <= 64; px, at = [], 0; levs = [levels(a, 4 if a.shape[0] < 1024 or i < BASE else 16) for i, a in enumerate(pics)]
    for L in levs: px.append((at, L[0].shape[0], len(L), 0)); at += sum(l.shape[0] ** 2 for l in L)
    start = 161 + first * 2; h = np.zeros((161, 4), '<f4'); h[0] = (1349, len(table), len(pics), start); h[1:1 + len(table)] = table; h[97:97 + len(px)] = px; assert at < 2 ** 27
    h.view('<u4')[97:97 + len(px), 3] = [p[0] for p in px]     # first texel again, as a whole number: a float cannot hold it exactly
    with open(OUT, 'wb') as f:
        f.write(h.tobytes()); [f.write(v.astype('<f4').tobytes()) for v in verts]
        for L in levs:
            for l in L: f.write((np.clip(l, 0, 1) * 255 + .5).astype(np.uint8).tobytes())
    print(OUT, os.path.getsize(OUT) // 1048576, 'MB', len(pics), 'pictures')
