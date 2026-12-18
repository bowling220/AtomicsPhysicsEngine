#version 460
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "tree.glsl"
layout(location = 0) out vec3 vP; layout(location = 1) out vec3 vN; layout(location = 2) out vec2 vT; layout(location = 3) out float vO; layout(location = 4) out flat ivec2 vL; layout(location = 5) out flat vec4 vH;   // vO: how open to the sky; vL: picture, kind; vH: its random numbers, height of its foot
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
  if(fineGrass(kind)){blade(t,e,kind,detail);return;}
  vec4 mesh = pc.g.TREE.d[1 + m]; int at = 161 + 2 * (int(mesh.x) + gl_VertexIndex); vec4 a = pc.g.TREE.d[at], b = pc.g.TREE.d[at + 1];
  float ca = cos(e.x), sa = sin(e.x); if (detail == 2) { vec2 d = normalize(pc.g.cam.xz - t.xz + 1e-4); ca = d.y; sa = -d.x; }   // the flat picture turns towards you
  mat3 R = mat3(vec3(ca, 0, sa), vec3(0, 1, 0), vec3(-sa, 0, ca)); vec3 p = R * a.xyz * t.w, n = detail == 2 ? normalize(R * vec3((a.w - 0.5) * 1.5, 0.35, 0.55)) : R * unocta(b.xy);
  // wind: the whole plant leans with slow gusts that travel over the land, and its outer parts shiver
  float up = a.y * t.w, W = pc.g.wind.w * 0.2, gust = (gustAt(t.xz) * 0.85 + 0.15 * sin(1.3 * W + t.x * 0.31 + t.z * 0.2)) * pow(pc.g.wind.z / 5.0, 1.25); bool tree = kind < 8 || palm(kind), stiff = kind == 8 || kind == 9 || kind == 23;
  if (!stiff) { gust = min(gust, tree ? 6.0 : 3.2); float bend = tree ? 0.0011 * up * up * min(1.0, 9.0 / max(mesh.z * t.w, 1.0)) : 0.30 * up * up / (0.25 + up); p.xz += pc.g.wind.xy * bend * gust * (1.0 + 0.35 * sin(2.1 * W + e.y * 6.28)); gust = min(gust, 3.0); if (detail < 2) { float out_ = tree ? smoothstep(0.1, 1.0, length(a.xz) / mesh.w) * 0.035 : up * 0.05; p += vec3(sin(3.1 * W + p.x * 2.3 + p.y * 1.7), 0.7 * sin(2.7 * W + p.z * 2.9 + p.x), sin(3.7 * W + p.y * 2.1 + p.z * 1.3)) * out_ * gust; } }
  vP = t.xyz + p; if (MAP == 2) { vec2 d = t.xz - pc.g.cam.xz; vP.y -= dot(d, d) / (2.0 * PL.R); } if (!tree && !stiff && kind != 10 && kind != 11) { vec2 d = vP.xz - pc.g.cam.xz; float l = length(d), k = smoothstep(0.75, 0.15, l) * step(t.y, pc.g.cam.y); vP.xz += d / max(l, 0.05) * k * up * 1.1; vP.y -= k * up * 0.45; }   // it gives way where you walk
  vN = n; vT = vec2(a.w, b.z); vL = ivec2(int(floor(b.w)), kind); vO = fract(b.w); vH = vec4(e.yzw, t.y); vec3 v = vP - pc.g.cam; gl_Position = shifted(vec4(dot(v, pc.g.right) * pc.g.fx, -dot(v, pc.g.up) * pc.g.fy, 0.015, dot(v, pc.g.fwd)));
}
