#version 460
#extension GL_GOOGLE_include_directive : require
// Bodies have no stored mesh: a cube of squares is blown up onto the shape by its gauge. k and the number of squares along an edge come from body.comp.
// One instance per body, at the nearest periodic image to the camera.
#include "common.glsl"
#include "bodies.glsl"
#include "tree.glsl"
#include "palm.glsl"
#include "icecrack.glsl"
vec3 clumpPoint(Body b, vec4 is, vec3 d, float mean) { float c = clod(d, d * b.r / mean, b.seed, is), w = neck(d.y, b.r.y / b.r.x, is, b.seed); if (is.w > 0.5) { vec3 v = d * c; v.xz *= w; return v * b.r; } vec3 v = d * b.r; v.xz *= w; return v + normalize(d / b.r) * (c - 1.0) * b.r.x * min(w, 1.2); }   // clods stand out from the surface by their own size, however far it is pulled
vec4 onTop(vec2 p) { vec2 q = p / DX - 0.5; ivec2 i = ivec2(floor(q)); vec2 t = q - vec2(i); V4 b = pc.g.TP[0]; return mix(mix(b.d[idx(i)], b.d[idx(i + ivec2(1, 0))], t.x), mix(b.d[idx(i + ivec2(0, 1))], b.d[idx(i + ivec2(1, 1))], t.x), t.y); }
vec3 rockPoint(Body b, vec3 d, float size) { vec3 v = d / gauge(b, d).w * b.r; return v + normalize(v) * crag(v, size, b.seed); }
layout(location = 0) out vec3 vX; layout(location = 1) out vec3 vP; layout(location = 2) out flat int vI; layout(location = 3) out vec3 vN; layout(location = 4) out vec2 vT; layout(location = 5) out flat int vM;   // vM: 1 = a stored mesh with its own normals and picture, 2 = sand on the shovel
vec3 heap(vec2 g) { vec2 q = g * 2.0 - 1.0; float s = max(0.0, (1.0 - q.x * q.x) * (1.0 - q.y * q.y)); return vec3(-0.66 + 0.265 * q.x, -0.8 + 2.6 * pc.g.tool.y * pow(s, 0.6) * (0.82 + 0.30 * vnoise(g * 5.0) + 0.22 * vnoise(g * 17.0 + 3.0)), 0.80 * q.y * (0.85 + 0.15 * q.x)); }   // in the shovel's own frame
// a piece of a palm's trunk: the same skin as on the standing palm (palm.glsl), and two ends. vM 6; vN is longer where the wood is bare
void log_(Body b, int id) {
  vec4 k0 = pc.g.RK.d[id * 12], cut = pc.g.RK.d[id * 12 + 4]; Palm p = palmFrom(pc.g.RK.d[id * 12 + 1]); vec3 mid, x, n; float hl, bare = 0.0; vec4 q0 = logRest(p, k0.y, k0.z, false, mid, hl), Q = qmul(b.q, qinv(q0)); int v = gl_VertexIndex - 7000000; bool close = v < 500000; if (!close) v -= 500000; vM = 6;
  logCorner(p, k0.yz, cut.xyz, v, close, id, x, n, vT, bare);
  vX = qrot(qinv(q0), x - mid) / b.r; vN = qrot(qinv(q0), n) * (1.0 + bare); vP = drawPosition(b) + qrot(Q, x - mid); vec3 w = vP - pc.g.cam; gl_Position = shifted(vec4(dot(w, pc.g.right) * pc.g.fx, -dot(w, pc.g.up) * pc.g.fy, 0.015, dot(w, pc.g.fwd)));
}
void main() {
  int id = gl_InstanceIndex; Body b = getBody(pc.g.B[pc.b], id); vI = id; vX = vP = vN = vec3(0.0); vT = vec2(0.0); vM = 0; gl_Position = vec4(0, 0, 0, 1); if (b.type == 0) return; if (b.type == LOG) { log_(b, id); return; }
  vec3 p = drawPosition(b); int K = gl_VertexIndex / 100000, n = gl_VertexIndex % 100000, face = n / (K * K * 6), c = n % (K * K * 6), q = c / 6, k = c % 6; vec2 g = vec2(q % K, q / K) + vec2(k == 1 || k == 2 || k == 4, k == 2 || k == 4 || k == 5); g = tan((g / float(K) * 2.0 - 1.0) * PI / 4.0);   // even angles
  vec3 d = face < 2 ? vec3(1, g) : face < 4 ? vec3(g.y, 1, g.x) : vec3(g, 1); if ((face & 1) == 1) d = -d; d = normalize(d); vec4 shape = gauge(b, d); vX = d / shape.w;
  if (b.type == ROCK) {
    float size = pow(b.r.x * b.r.y * b.r.z, 1.0 / 3.0); if (iceBody(id)) { vN = normalize(shape.xyz / b.r); vM = 3; vP = p + rot(b.q) * (vX * b.r); vec3 w = vP - pc.g.cam; gl_Position = shifted(vec4(dot(w, pc.g.right) * pc.g.fx, -dot(w, pc.g.up) * pc.g.fy, 0.015, dot(w, pc.g.fwd))); return; } vec3 v = rockPoint(b, d, size); vX = v / b.r; vN = normalize(shape.xyz / b.r); vM = 3;
    if (K >= 4) { float e = 0.8 / float(K); vec3 a = normalize(cross(d, abs(d.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0))), z = cross(d, a), n = cross(rockPoint(b, normalize(d + e * z), size) - v, rockPoint(b, normalize(d + e * a), size) - v); vN = normalize(dot(n, d) < 0.0 ? -n : n); }
  }
  int mv = gl_VertexIndex - 5000000, own = propOf(b.type) >= 0 ? int(pc.g.PROP[propOf(b.type)].d[0].y) : 0; bool stored = mv >= 0 && mv < 1000000;
  if (isBin(b.type) && (!stored || mv >= own)) {                 // turned on a wheel: outside, rim, inside and bottom (48 x 14 squares), what is in it (48 x 8), the handle
    int v = stored ? mv - own + 4032 : gl_VertexIndex - 6000000, q = v / 6, k = v % 6; vec2 c = vec2(k == 1 || k == 2 || k == 4, k == 2 || k == 4 || k == 5); vM = 5; vec4 f = pc.g.RK.d[id * 12 + 1];
    const vec2 P[15] = vec2[](vec2(0.0, -1.0), vec2(0.76, -1.0), vec2(0.79, -0.97), vec2(0.80, -0.90), vec2(0.87, -0.2), vec2(0.945, 0.60), vec2(0.955, 0.66), vec2(0.985, 0.70), vec2(1.0, 0.97), vec2(0.975, 1.0), vec2(0.935, 0.98), vec2(0.86, 0.2), vec2(0.73, -0.92), vec2(0.70, -0.94), vec2(0.0, -0.94));   // radius and height, from the middle of the bottom round to the inside
    if (q < 672) { int s = q / 48; vec2 A = P[s], B = P[s + 1], e = B - A, h = mix(A, B, c.y), nn = normalize(vec2(e.y * b.r.y / b.r.x, -e.x)); float an = (float(q % 48) + c.x) / 48.0 * 2.0 * PI; vX = vec3(h.x * cos(an), h.y, h.x * sin(an)); vN = normalize(vec3(nn.x * cos(an), nn.y, nn.x * sin(an))); vT = vec2(s < 9 ? 0.0 : 1.0, h.y); }
    else if (q < 1056) {
      q -= 672; if (f.x < 0.004) return; vec3 up = vec3(0, 1, 0) * rot(b.q); float w = pc.g.RK.d[id * 12].w, rho = (float(q / 48) + c.y) / 8.0, an = (float(q % 48) + c.x) / 48.0 * 2.0 * PI, level = 0.06 + 0.94 * min(f.x, 1.0), wide = (own > 0 ? binDrawn(b.type, level) : binWide(level)) * 0.985, solid = smoothstep(0.75, 0.35, w); vec2 d = vec2(cos(an), sin(an)) * rho * wide;
      vec2 tilt = up.y > 0.1 ? -up.xz / up.y * b.r.x / b.r.y * mix(1.0, 0.55, solid) : vec2(0.0); float y = 2.0 * level - 1.0 + dot(tilt, d) + solid * (0.13 * (1.0 - rho * rho) * min(1.0, f.x * 4.0) + 0.05 * (vnoise(d * 7.0 + float(id)) - 0.5)) + (1.0 - solid) * 0.012 * sin(9.0 * d.x + 7.0 * pc.g.time) * min(1.0, length(b.v) * 2.0);
      y = clamp(y, -0.93, 1.16); if (y < 0.98) d *= min(1.0, (own > 0 ? binDrawn(b.type, clamp(y * 0.5 + 0.5, 0.0, 1.0)) : binWide(clamp(y * 0.5 + 0.5, 0.0, 1.0))) / wide * 0.995 / max(rho, 1e-3) * rho); vX = vec3(d.x, y, d.y); vN = normalize(vec3(-tilt.x, 1.0, -tilt.y) + solid * vec3(d.x, 0.0, d.y) * 0.22); vT = vec2(2.0, w); }
    else { q -= 1056; if (b.type != BUCKET || q >= 144) return; float an = mix(0.02, 0.98, (float(q / 6) + c.y) / 24.0) * PI, t = (float(q % 6) + c.x) / 6.0 * 2.0 * PI; vec3 o = vec3(cos(an) * 1.03, 0.80 + 0.0 * sin(an), 0.0), r = vec3(cos(an), 0.0, sin(an)); o = vec3(1.04 * cos(an), 0.78 - 0.10 * sin(an), 1.06 * sin(an)); vec3 n = r * cos(t) + vec3(0, 1, 0) * sin(t); vX = o + n * 0.026; vN = n; vT = vec2(3.0, 0.0); }   // it hangs down on one side
  }
  if (b.type == CLUMP) {
    vec4 is = clumpOf(id); float mean = pow(b.r.x * b.r.y * b.r.z, 1.0 / 3.0); vM = 4; int more = n - K * K * 36;
    if (more >= 0) {                   // a drop or a crumb that goes round it
      int m = more / 576, v = more % 576, f = v / 96, q2 = (v % 96) / 6, k2 = v % 6; vec2 u = tan((vec2(q2 % 4, q2 / 4) / 4.0 + vec2(k2 == 1 || k2 == 2 || k2 == 4, k2 == 2 || k2 == 4 || k2 == 5) / 4.0 - 0.5) * 0.5 * PI); d = normalize(f < 2 ? vec3(f == 0 ? 1 : -1, u) : f < 4 ? vec3(u.y, f == 2 ? 1 : -1, u.x) : vec3(u, f == 4 ? 1 : -1));
      vec4 o = moonOf(m, b.seed, is.w > 0.5, 1.0); float e = is.w > 0.5 ? 1.0 + 0.10 * sin(5.0 * pc.g.time + 3.0 * d.y + float(m)) : 0.65 + 0.7 * n3(d * 1.6 + float(m) * 7.0); vX = o.xyz + d * e * o.w * mean / b.r; vN = d;
    } else { vec3 a = normalize(cross(d, abs(d.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0))), z = cross(d, a), v = clumpPoint(b, is, d, mean); const float e = 0.035; vec3 n_ = cross(clumpPoint(b, is, normalize(d + e * z), mean) - v, clumpPoint(b, is, normalize(d + e * a), mean) - v); vX = v / b.r; vN = normalize(dot(n_, d / b.r) < 0.0 ? -n_ : n_); }
  }
  if (stored && !(isBin(b.type) && mv >= own)) {
    V4 M = pc.g.PROP[propOf(b.type)]; int v = gl_VertexIndex - 5000000, nv = int(M.d[0].y);
    if (v < nv) { vec4 a = M.d[2 + 2 * v], e = M.d[3 + 2 * v]; vX = a.xyz; vN = e.xyz; vT = vec2(a.w, e.w); vM = 1; }
    else { v -= nv; int q = v / 6, k = v % 6; vec2 g = (vec2(q % 24, q / 24) + vec2(k == 1 || k == 2 || k == 4, k == 2 || k == 4 || k == 5)) / 24.0; vec2 e = vec2(0.03, 0.0); vX = heap(g); vN = normalize(cross((heap(g + e.yx) - heap(g - e.yx)) * b.r, (heap(g + e.xy) - heap(g - e.xy)) * b.r)); vT = g; vM = 2; }
  }
  vP = p + rot(b.q) * (vX * b.r); if (b.type == CLUMP) vP += pc.g.RK.d[id * 12 + 2].xyz * (1.0 - vX.y * vX.y);
  if (isShelf(b.type) && id < NB && inWin(vP.xz)) { float up = b.type == ROCK ? (rot(b.q) * vN).y : vP.y > p.y ? 1.0 : 0.0; vec4 t = onTop(vP.xz); if (t.x > 0.0) { float top, bottom; if (bodyAt(idx(ivec2(floor(vP.xz / DX))), top, bottom) == id || up > 0.5) vP.y += min(t.x, 0.6) * smoothstep(0.0, 0.5, up); } }   // sand heaped on it
  vec3 v = vP - pc.g.cam; gl_Position = shifted(vec4(dot(v, pc.g.right) * pc.g.fx, -dot(v, pc.g.up) * pc.g.fy, 0.015, dot(v, pc.g.fwd)));
}
