"""Turns the Vulkan shaders into ones for OpenGL 4.6: GLSL -> GLSL without addresses -> SPIR-V as OpenGL reads it, in one file.

OpenGL knows no addresses. All that the card keeps lies in one big buffer, and an address becomes a place in it, in steps of 16
bytes: pc.g.U[k].d[i] turns into v4_.d[g_.U[k].x + (i)]. What the processor writes or reads has a binding of its own (HOST).
native/beach/gl.cpp is the other half of this. The first step is the one of ../dx12/translate.py.
Called by native/build.bat after that one. Only what has changed is made anew.
Usage: python translate.py OBJ    writes OBJ/gl.pack and OBJ/gl_layout.inc; needs VULKAN_SDK
"""
import concurrent.futures as cf, glob, hashlib, json, os, re, struct, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'dx12'))
sys.dont_write_bytecode = True
import translate as dx  # noqa: E402

STEP = {'v4_': '', 'u1_': ' * 4u', 'pairs_': ' * 2u'}  # how many of each fit into 16 bytes
HOST = {'g_.UIV.x': 'ui_', 'g_.ST.x': 'st_'}
BIND = {'V4_': 0, 'U1_': 1, 'Pairs_': 2, 'Store_': 3, 'Gear_': 4}
MORE = '''
layout(binding = 5, std430) buffer Ui_ { vec4 d[]; } ui_;
layout(binding = 6, std430) buffer St_ { vec4 d[]; } st_;
layout(binding = 7, std430) buffer In_ { uint n, a, b, c; uint d[]; } in_;
'''


def close(s, i):
    d = 0
    while True:
        d += (s[i] == '[') - (s[i] == ']')
        i += 1
        if not d: return i


def change(name, s):
    if name == 'page.comp':  # it reads through one name what it also writes
        a, b = s.split('  if (pc.k == 1u) {\n', 1)
        b, c = b.split('  if (pc.k == 2u) {\n', 1)
        assert '    O = pc.g.INP;\n' in b
        b = b.replace('    O = pc.g.INP;\n', '').replace('O.d[', 'in_.d[')
        s = a + '  if (pc.k == 1u) {\n' + b + '  if (pc.k == 2u) {\n' + c
    s = dx.change(name, s)
    s = re.sub(r'\b(v4_|u1_|pairs_|gear_|store_|pln_)\[512\];', r'\1;', s)
    s = s.replace('layout(set = 5, binding = 0, scalar) buffer Globals_', 'layout(binding = 10, std140) uniform Globals_')
    s = s.replace('layout(set = 6, binding = 0, scalar) buffer Planet_', 'layout(binding = 11, std140) uniform Planet_')
    for k, b in BIND.items(): s = re.sub(r'layout\(set = \d, binding = 0, scalar\) buffer ' + k, f'layout(binding = {b}, std430) buffer {k}', s)
    s = re.sub(r'#extension GL_EXT_scalar_block_layout[^\n]*\n', '', s)
    s = s.replace('layout(push_constant, scalar) uniform PC', MORE + 'layout(binding = 12, std140) uniform PC')
    s = s.replace('gl_VertexIndex', 'gl_VertexID').replace('gl_InstanceIndex', '(gl_BaseInstance + gl_InstanceID)')
    s = re.sub(r'\bset = \d+, *', '', s)
    at = len(s)
    while True:  # from the back: an index may hold another one
        at, t = max((s.rfind(t + '[', 0, at), t) for t in ('v4_', 'u1_', 'pairs_', 'gear_', 'store_', 'pln_'))
        if at < 0: return s
        e = close(s, at + len(t))
        place = s[at + len(t) + 1:e - 1]
        if place in HOST: s = s[:at] + HOST[place] + s[e:]
        elif t in STEP and s[e:e + 3] == '.d[':
            f = close(s, e + 2)
            s = s[:at] + f'{t}.d[{place}{STEP[t]} + uint({s[e + 3:f - 1]})]' + s[f:]
        else: s = s[:at] + t + s[e:]


def one(f, out):
    p = os.path.join(out, f)
    text = subprocess.run([os.path.join(dx.BIN, 'glslc.exe'), '--target-env=opengl4.5', '-E', '-I', out, p], capture_output=True).stdout
    mark = hashlib.sha256(text + ME).hexdigest()
    try:
        if open(p + '.mark').read() == mark: return f, ''
    except OSError: pass
    e = dx.run(os.path.join(dx.BIN, 'glslc.exe'), '--target-env=opengl4.5', LEVEL, '-I', out, p, '-o', p + '.spv')
    if e: return f, e
    open(p + '.mark', 'w').write(mark)
    return f, ''


def layout(out):
    """Globals and Planet as C++ has them, tightly packed, and as a uniform block has them: from, to, bytes of every number"""
    size = {'float': 4, 'int': 4, 'uint': 4, 'vec2': 8, 'uvec2': 8, 'ivec2': 8, 'vec3': 12, 'ivec3': 12, 'vec4': 16, 'ivec4': 16, 'uvec4': 16}
    both = []
    for way in ('scalar', 'std140'):
        p = os.path.join(out, 'layout_' + way)
        s = open(os.path.join(out, 'common.glsl'), encoding='utf-8').read()
        s = '#version 460\n#extension GL_EXT_scalar_block_layout : require\n#extension GL_GOOGLE_include_directive : require\n' + s
        s += '\nlayout(local_size_x = 1) in;\nvoid main() { u1_.d[0] = uint(g_.time + pln_.R); }\n'
        planet = open(os.path.join(out, 'planet.glsl'), encoding='utf-8').read()
        s = s.replace('#include "planet.glsl"', planet)
        if way == 'scalar': s = re.sub(r'(binding = 1[01]), std140\) uniform', r'\1, scalar) buffer', s)
        s = re.sub(r'layout\(binding = (\d+)', r'layout(set = 0, binding = \1', s)
        open(p + '.comp', 'w', encoding='utf-8').write(s)
        e = dx.run(os.path.join(dx.BIN, 'glslc.exe'), '--target-env=vulkan1.3', '-O0', '-I', out, p + '.comp', '-o', p + '.spv')
        if e: sys.exit(e)
        r = json.loads(subprocess.run([os.path.join(dx.BIN, 'spirv-cross.exe'), p + '.spv', '--reflect'], capture_output=True, text=True).stdout)
        both.append({t['name']: t['members'] for t in r['types'].values() if t['name'] in ('Globals_', 'Planet_')})
    text = ''
    for name in ('Globals_', 'Planet_'):
        lines, end = [], 0
        for a, b in zip(both[0][name], both[1][name]):
            assert a['name'] == b['name'] and len(a.get('array', [1])) == 1
            n = size[a['type']]
            for i in range(a.get('array', [1])[0]):
                x, y = a['offset'] + i * a.get('array_stride', 0), b['offset'] + i * b.get('array_stride', 0)
                if lines and lines[-1][0] + lines[-1][2] == x and lines[-1][1] + lines[-1][2] == y: lines[-1][2] += n
                else: lines.append([x, y, n])
                end = max(end, y + n)
        text += f'const Piece {name.upper()}[] = {{ ' + ', '.join('{ %d, %d, %d }' % tuple(l) for l in lines) + f' }};\nconst int {name.upper()}SIZE = {(end + 15) & ~15};\n'
    return text


ME = open(__file__, 'rb').read() + dx.ME
LEVEL = '-O0'

if __name__ == '__main__':
    obj = os.path.abspath(sys.argv[1])
    out = os.path.join(obj, 'gl')
    os.makedirs(out, exist_ok=True)
    for f in glob.glob(os.path.join(dx.SRC, '*')):
        n = os.path.basename(f)
        dx.write(os.path.join(out, n), change(n, open(f, encoding='utf-8').read()).encode())
    todo = sorted(os.path.basename(f) for e in ('comp', 'vert', 'frag') for f in glob.glob(os.path.join(dx.SRC, '*.' + e)))
    todo.remove('surfcoarse.vert')  # two pixels cannot share a colour here
    bad = 0
    with cf.ThreadPoolExecutor(max(2, (os.cpu_count() or 4) * 3 // 4)) as ex:
        for f, e in ex.map(lambda f: one(f, out), todo):
            bad += bool(e)
            if e: print(f'{f}: ' + ' | '.join(l for l in e.splitlines() if 'error' in l.lower())[:600])
    if bad: sys.exit(1)
    head, body, at = b'', b'', 4 + 56 * len(todo)
    for n in todo:
        d = open(os.path.join(out, n + '.spv'), 'rb').read()
        head += struct.pack('48sII', n.encode(), at + len(body), len(d))
        body += d
    dx.write(os.path.join(obj, 'gl.pack'), struct.pack('I', len(todo)) + head + body)
    dx.write(os.path.join(obj, 'gl_layout.inc'), layout(out).encode())
    print(f'{len(todo)} shaders for OpenGL, {len(body) / 1e6:.1f} MB')
