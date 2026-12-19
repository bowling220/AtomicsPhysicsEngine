#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "tree.glsl"
#include "palm.glsl"
layout(location = 0) out vec3 vP; layout(location = 1) out vec3 vN; layout(location = 2) out vec2 vT; layout(location = 3) out float vO; layout(location = 4) out flat ivec2 vL; layout(location = 5) out flat vec4 vH; layout(location = 6) out float vS;   // vO: how open to the sky; vL: picture, kind; vH: its random numbers, height of its foot
// a corner of square g of a tube or a sheet
vec2 cornerOf(int v, ivec2 g) { int q = v / 6, k = v % 6; return vec2(q % g.x, q / g.x) + vec2(k == 1 || k == 2 || k == 4, k == 2 || k == 4 || k == 5); }
// palm.glsl: one corner of a palm. vL.x says which part: 0 trunk, 1 stalk, 2 a leaflet, 3 a sheet of leaflets, 4 a coconut. vS: how much sun its own crown lets through
void palmCorner(vec4 t, vec4 e, int kind, int detail) {
  Palm p = palmOf(kind, e.yzw, t.w); int v = gl_VertexIndex; float ca = cos(e.x), sa = sin(e.x); mat3 R = mat3(vec3(ca, 0, sa), vec3(0, 1, 0), vec3(-sa, 0, ca)); vec3 x = vec3(0.0), n = vec3(0, 1, 0), d, m, S = pc.g.sun * R; vP = vN = vec3(0.0); vT = vec2(0.0); vO = 1.0; vS = 1.0; vL = ivec2(0, kind); gl_Position = vec4(0, 0, 0, 1);
  float W = pc.g.wind.w * 0.2, gust = min((gustAt(t.xz) * 0.85 + 0.15 * sin(1.3 * W + t.x * 0.31 + t.z * 0.2)) * pow(pc.g.wind.z / 5.0, 1.25), 6.0), loose = 0.0, rnd = 0.0, age = 0.0;   // loose: metres this corner gives way to the wind, besides the trunk
  ivec2 tg = trunkGrid(detail), rg = ribGrid(detail), ng = nutGrid(detail); int perLeaf = corners(rg) + leafletCorners(detail); vec3 top = palmAxis(p, 1.0);
  if (v < corners(tg)) {
    vec2 c = cornerOf(v, tg); float h = c.x / float(tg.x), a = c.y / float(tg.y) * 2.0 * PI; h = p.tall ? mix(h * h, h, 0.65) : h; h = h * 1.05 - 0.05; vec3 o = palmAxis(p, h), al = normalize(palmAxis(p, h + 0.01) - palmAxis(p, h - 0.01)), z = normalize(cross(vec3(1, 0, 0), al)), y = cross(al, z); n = y * cos(a) + z * sin(a); x = o + n * palmThick(p, h); vT = vec2(c.y / float(tg.y), p.H * h); vO = 1.0 - 0.55 * exp(-max(0.0, p.H * (1.0 - h)) / (0.5 * p.L));
  } else if ((v -= corners(tg)) < PALM_LEAVES * perLeaf) {
    int i = v / perLeaf; v %= perLeaf; if (i >= p.green + p.dry) return; Leaf l = palmLeaf(p, i); age = l.age; rnd = hash3(ivec2(i, p.key), 903).x; float stiff = age > 1.0 ? 0.4 : 1.0; l.lift += 0.035 * gust * stiff * sin(2.3 * W + float(i) * 1.7 + t.x); l.roll += 0.10 * gust * sin(1.9 * W + float(i) * 2.9);
    if (v < corners(rg)) {             // the stalk and rib: flat and broad where it holds on, thin at the tip
      vec2 c = cornerOf(v, rg); float u = c.x / float(rg.x), a = c.y / float(rg.y) * 2.0 * PI; x = leafRib(l, u, d, m); float th = p.size * (0.005 + 0.016 * (1.0 - u) + 0.020 * exp(-u * 14.0)), wd = th * (1.0 + 2.2 * exp(-u * 11.0)); n = normalize(l.s * cos(a) / wd + m * sin(a) / th); x += l.s * (cos(a) * wd) + m * (sin(a) * th); vL.x = 1; vT = vec2(u, a); loose = u * u * 0.05 * l.len;
    } else {
      v -= corners(rg); float u, w, sd; vec3 wide;
      if (detail == 0) { int j = v / 12, q = v % 12; sd = (j & 1) == 0 ? 1.0 : -1.0; vec3 h = hash3(ivec2(j, p.key + i * 131), 904); u = (float(j / 2) + 0.5 + 0.5 * (h.x - 0.5)) / float(LEAFLETS); int k = q % 6; bool far = k == 1 || k == 2 || k == 4; w = q < 6 ? (far ? 0.42 : 0.0) : (far ? 1.0 : 0.42); if (age > 0.7 && h.z < 0.10 * age) w *= 0.45; x = leaflet(l, u, sd, w, h.y, n, wide); x += wide * ((k == 2 || k == 4 || k == 5 ? 1.0 : -1.0) * LEAFLET_HALF * p.size * leafletWide(w) * (age > 1.0 ? 0.6 : 1.0)); n = normalize(n + (k == 2 || k == 4 || k == 5 ? 0.35 : -0.35) * wide + (h - 0.5) * 0.35); vL.x = 2; rnd = h.y; u = (float(j / 2) + 0.5) / float(LEAFLETS); }
      else { ivec2 g = sheetGrid(detail); sd = v < corners(g) ? 1.0 : -1.0; vec2 c = cornerOf(v % corners(g), g) / vec2(g); u = c.x; w = c.y; x = leaflet(l, u, sd, w, 0.5, n, wide); vL.x = 3; }
      vT = vec2(u, w); loose = (u * u * 0.05 + 0.012 * w * w) * l.len; x.y += 0.016 * l.len * w * w * min(gust, 3.0) * sin(6.1 * W + u * 23.0 + float(i) * 2.1 + sd);
    }
    vO = clamp(0.52 + 0.30 * smoothstep(0.1, 1.0, length(x.xz - top.xz) / p.L) + 0.35 * (x.y - top.y) / p.L, 0.15, 1.0); vS = palmSun(p, x, S);
  } else {
    v -= PALM_LEAVES * perLeaf; if (detail == 2) return; int i = v / corners(ng); if (i >= p.nuts) return; vec3 h = hash3(ivec2(i, p.key), 905); vec2 c = cornerOf(v % corners(ng), ng) / vec2(ng) * vec2(PI, 2.0 * PI); n = vec3(sin(c.x) * cos(c.y), cos(c.x), sin(c.x) * sin(c.y)); float az = float(i) * 2.2 + h.x, r = p.size * (0.095 + 0.03 * h.y);
    x = top + vec3(cos(az) * 0.22, -0.16 - 0.16 * h.z, sin(az) * 0.22) * p.size + n * r * vec3(1.0, 1.22 - 0.25 * n.y, 1.0); vL.x = 4; vT = c; rnd = h.y; age = fract(h.x * 5.0); vO = 0.45 + 0.1 * n.y;
  }
  if (vL.x == 0 || vL.x == 4) vS = palmSun(p, x, S);
  float bend = 0.0011 * x.y * x.y * min(1.0, 9.0 / max(p.H, 1.0)); x = R * x; n = R * n; x.xz += pc.g.wind.xy * (bend * gust * (1.0 + 0.35 * sin(2.1 * W + e.y * 6.28)) + loose * gust);
  vP = t.xyz + x; vec2 o = t.xz - pc.g.cam.xz; vP.y -= dot(o, o) / (2.0 * PL.R); vN = n; vH = vec4(e.y, age, rnd, t.y); vec3 q = vP - pc.g.cam; gl_Position = shifted(vec4(dot(q, pc.g.right) * pc.g.fx, -dot(q, pc.g.up) * pc.g.fy, 0.015, dot(q, pc.g.fwd)));
}
void blade(vec4 t, vec4 e, int kind, int detail) {
  int segs=grassSegments(detail), i=gl_VertexIndex, strand=i/(segs*6), edge=i%6;
  float s=float((i/6)%segs + (edge==2 || edge==4 || edge==5 ? 1 : 0))/float(segs);
  float side=edge==1 || edge==2 || edge==4 ? 1.0 : -1.0;
  ivec2 key=ivec2(floor(t.xz*530.0)); vec3 a=hash3(key,strand+601), b=hash3(key,strand+641);
  float theta=6.283185*a.x; vec2 heading=vec2(cos(theta),sin(theta)), tangent=vec2(-heading.y,heading.x);
  vec2 root=0.105*t.w*sqrt(a.y)*heading;
  float height=t.w*mix(0.085,0.235,a.z), reach=t.w*mix(0.028,0.145,b.y);
  float gust=0.75*gustAt(t.xz)+0.15*sin(0.5*pc.g.wind.w+t.x*0.88+b.x*6.28);   // the wind has blown 5 m in a second of fair weather
  vec2 wind=pc.g.wind.xy*height*0.34*gust*min(pow(pc.g.wind.z/5.0,1.2),2.8);
  vec2 bend=heading*reach+wind; float width=mix(0.0020,0.0052,b.z)*t.w * max(0.045,pow(1.0-s,0.74));
  vec2 off=root+bend*s*s+tangent*(side*width);
  float nearWalk=(1.0-smoothstep(0.14,0.49,distance(t.xz+root,pc.g.cam.xz)))*step(t.y,pc.g.cam.y);
  vec2 away=normalize(t.xz+root-pc.g.cam.xz+vec2(0.0001));
  off+=away*nearWalk*height*s*s*0.54;
  vP=t.xyz+vec3(off.x,height*s*(1.0-0.17*s-0.28*nearWalk),off.y);
  vN=normalize(vec3(heading.x,0.57,heading.y)); vT=vec2(side,s); vL=ivec2(0,kind); vO=b.x; vH=vec4(a.z,t.w>2.0 ? 0.9+0.6*b.z : b.z,b.y,t.y);
  vec3 v=vP-pc.g.cam; gl_Position = shifted(vec4(dot(v,pc.g.right)*pc.g.fx,-dot(v,pc.g.up)*pc.g.fy,0.015,dot(v,pc.g.fwd)));
}
void main() {
  int m = gl_InstanceIndex / SLOTS, kind = m / 3, detail = m % 3; vec4 t = pc.g.INST.d[2 * gl_InstanceIndex], e = pc.g.INST.d[2 * gl_InstanceIndex + 1];
  vS = 1.0; if (palm(kind)) { palmCorner(t, e, kind, detail); return; }
  if(fineGrass(kind)){blade(t,e,kind,detail);return;}
  vec4 mesh = pc.g.TREE.d[1 + m]; int at = 161 + 2 * (int(mesh.x) + gl_VertexIndex); vec4 a = pc.g.TREE.d[at], b = pc.g.TREE.d[at + 1];
  float ca = cos(e.x), sa = sin(e.x); if (detail == 2) { vec2 d = normalize(pc.g.cam.xz - t.xz + 1e-4); ca = d.y; sa = -d.x; }   // the flat picture turns towards you
  mat3 R = mat3(vec3(ca, 0, sa), vec3(0, 1, 0), vec3(-sa, 0, ca)); vec3 p = R * a.xyz * t.w, n = detail == 2 ? normalize(R * vec3((a.w - 0.5) * 1.5, 0.35, 0.55)) : R * unocta(b.xy);
  // wind: the whole plant leans with slow gusts that travel over the land, and its outer parts shiver
  float up = a.y * t.w, W = pc.g.wind.w * 0.2, gust = (gustAt(t.xz) * 0.85 + 0.15 * sin(1.3 * W + t.x * 0.31 + t.z * 0.2)) * pow(pc.g.wind.z / 5.0, 1.25); bool tree = kind < 8, stiff = kind == 8 || kind == 9 || kind == 23;
  if (!stiff) { gust = min(gust, tree ? 6.0 : 3.2); float bend = tree ? 0.0011 * up * up * min(1.0, 9.0 / max(mesh.z * t.w, 1.0)) : 0.30 * up * up / (0.25 + up); p.xz += pc.g.wind.xy * bend * gust * (1.0 + 0.35 * sin(2.1 * W + e.y * 6.28)); gust = min(gust, 3.0); if (detail < 2) { float out_ = tree ? smoothstep(0.1, 1.0, length(a.xz) / mesh.w) * 0.035 : up * 0.05; p += vec3(sin(3.1 * W + p.x * 2.3 + p.y * 1.7), 0.7 * sin(2.7 * W + p.z * 2.9 + p.x), sin(3.7 * W + p.y * 2.1 + p.z * 1.3)) * out_ * gust; } }
  vP = t.xyz + p; if (MAP == 2) { vec2 d = t.xz - pc.g.cam.xz; vP.y -= dot(d, d) / (2.0 * PL.R); } if (!tree && !stiff && kind != 10 && kind != 11) { vec2 d = vP.xz - pc.g.cam.xz; float l = length(d), k = smoothstep(0.75, 0.15, l) * step(t.y, pc.g.cam.y); vP.xz += d / max(l, 0.05) * k * up * 1.1; vP.y -= k * up * 0.45; }   // it gives way where you walk
  vN = n; vT = vec2(a.w, b.z); vL = ivec2(int(floor(b.w)), kind); vO = fract(b.w); vH = vec4(e.yzw, t.y); vec3 v = vP - pc.g.cam; gl_Position = shifted(vec4(dot(v, pc.g.right) * pc.g.fx, -dot(v, pc.g.up) * pc.g.fy, 0.015, dot(v, pc.g.fwd)));
}
