"""Looks for shaders that read or write past the end of a buffer. NVIDIA's cards mostly let that pass, AMD's lose the device.

python bounds.py OBJ          after translate.py: writes OBJ/bounds.pack, the DirectX 12 shaders with a check at every access
    set ATOMICS_BOUNDS=<that file> and start the game or a test with --dx12; it writes bounds.txt into its folder
python bounds.py OBJ FILE     says which places in the shaders the numbers in bounds.txt are
"""
import concurrent.futures as cf, glob, os, re, sys
import translate as t

CHECK = '''RWByteAddressBuffer bounds_ : register(u1, space8);
uint inside_(RWByteAddressBuffer b, uint slot, uint a, uint n, uint id) {
    uint s; b.GetDimensions(s);
    if (a >= s || a + n > s) {
        uint k; bounds_.InterlockedAdd(id * 20, 1u, k);
        if (k == 0) bounds_.Store3(id * 20 + 4, uint3(slot, a, s));
    }
    return a;
}
'''


def close(s, i):
    """the place of the bracket that closes the one at i"""
    d = 0
    while True:
        d += (s[i] in '([') - (s[i] in ')]')
        if not d: return i
        i += 1


def first(s, i):
    """the end of the first argument that begins at i"""
    d = 0
    while d or s[i] not in ',)':
        d += (s[i] in '([') - (s[i] in ')]')
        i += 1
    return i


def check(s, shader):
    tables = re.findall(r'RWByteAddressBuffer (\w+)\[512\]', s)
    last = [m.end() for m in re.finditer(r'^RWByteAddressBuffer.*;\n', s, re.M)]
    if not tables: return s, []
    out, at, sites = [], 0, []
    for m in re.finditer(r'\b(?:%s)\[' % '|'.join(tables), s):
        if s[m.start() - 20:m.start()].endswith('Buffer '): continue
        e = close(s, m.end() - 1)
        op = re.match(r'\]\.(Load|Store|Interlocked)([234]?)\w*(?:<\w+>)?\(', s[e:e + 40])
        if not op: continue
        a = e + op.end()
        b = first(s, a)
        slot, addr = s[m.end():e], s[a:b]
        # the table inside an index is checked at its own place
        line = s.rfind('\n', 0, m.start()) + 1
        sites.append((a, b, m[0][:-1], slot, addr, 4 * int(op[2] or 1), s[line:s.find('\n', a)].strip()[:300]))
    # from the inside out: an address can hold accesses of its own, so only the brackets are put in, and nothing is copied twice
    # that writes; loads can be repeated
    ins = []
    for k, (a, b, name, slot, addr, n, _) in enumerate(sites):
        ins += [(a, 1, f'inside_({name}[{slot}], {slot}, '), (b, 0, f', {n}, {shader << 12 | k & 4095})')]
    for at_, _, x in sorted(ins, reverse=True): s = s[:at_] + x + s[at_:]
    return s[:last[-1]] + CHECK + s[last[-1]:], [x[6] for x in sites]


if __name__ == '__main__':
    obj = os.path.abspath(sys.argv[1])
    src, out = os.path.join(obj, 'dx12'), os.path.join(obj, 'bounds')
    os.makedirs(out, exist_ok=True)
    names = sorted(os.path.basename(f)[:-5] for f in glob.glob(os.path.join(src, '*.hlsl')))
    if len(sys.argv) > 2:
        known = {}
        for l in open(sys.argv[2]):
            i, k, n, slot, a, size = map(int, l.split())
            if i not in known: known[i] = check(open(os.path.join(src, names[i] + '.hlsl')).read(), i)[1]
            print(f'{names[i]}: {n} times, buffer {slot} of {size} bytes, at {a}:')
            for x in known[i][k::4096]: print('    ' + x)
        sys.exit()

    def one(i):
        f = names[i]
        p = os.path.join(out, f)
        s, sites = check(open(os.path.join(src, f + '.hlsl')).read(), i)
        open(p + '.hlsl', 'w').write(s)
        stage, model = {'.comp': 'cs', '.vert': 'vs', '.frag': 'ps'}[os.path.splitext(f)[1]], '6_4' if f == 'surfcoarse.vert' else '6_0'
        for u in ('', '_u')[:1 + (f in t.UNDER)]:
            e = t.run(os.path.join(t.BIN, 'dxc.exe'), '-nologo', '-T', f'{stage}_{model}', '-E', 'main', '-Wno-everything',
                      *(['-D', 'SPIRV_CROSS_CONSTANT_ID_1=true'] if u else []), p + '.hlsl', '-Fo', p + u + '.dxil')
            if e: return f'{f}{u}: {e[:600]}'
        return ''

    with cf.ThreadPoolExecutor(6) as ex: bad = [e for e in ex.map(one, range(len(names))) if e]
    if bad: sys.exit('\n'.join(bad))
    size = t.pack([f + u for f in names for u in ('', '_u')[:1 + (f in t.UNDER)]], out, os.path.join(obj, 'bounds.pack'))
    print(f'{size / 1e6:.1f} MB')
