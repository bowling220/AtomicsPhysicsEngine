#version 460
#extension GL_GOOGLE_include_directive : require
// Leaves, needles, grass and bark. Light also comes through a leaf from behind; the trees' own shadow map darkens the inside of a crown.
#include "shade.glsl"
#include "tree.glsl"
layout(location = 0) in vec3 vP; layout(location = 1) in vec3 vN; layout(location = 2) in vec2 vT; layout(location = 3) in float vO; layout(location = 4) in flat ivec2 vL; layout(location = 5) in flat vec4 vH; layout(location = 0) out vec4 o;
void main() {
  cloudy = cloudLight(vP);
  int kind = palm(vL.y) ? 6 : vL.y;
  if(fineGrass(vL.y)) {
    vec3 S=pc.g.sun,N=normalize(vN),V=normalize(pc.g.cam-vP);
    float h=smoothstep(0.0,1.0,vT.y), light=0.37+0.62*abs(dot(N,S));
    vec3 albedo=mix(vec3(0.047,0.088,0.024),vec3(0.19,0.31,0.082),h);
    albedo=mix(albedo,albedo*vec3(1.25,1.02,0.63),vH.y)*mix(0.73,1.12,vH.x); if (MAP == 2) albedo *= mix(1.1, 1.9, h);
    float back=max(0.0,dot(-V,S)); vec3 col=albedo/PI*(ambient()*mix(0.43,0.96,h)+sunlight()*max(S.y,0.0)*light);
    col+=albedo/PI*sunlight()*0.20*h*back*back;
    o=vec4(finish(col,vP),1.0); return;
  }
  vec4 pic = pc.g.TREE.d[97 + vL.x]; vec2 dx = dFdx(vT) * pic.y, dy = dFdy(vT) * pic.y; float lod = 0.5 * log2(max(min(dot(dx, dx), dot(dy, dy)) * 0.5 + max(dot(dx, dx), dot(dy, dy)) * 0.5, 1e-6)) - 0.3 + log2(pc.g.jit.z); px = max(length(dFdx(vP)), length(dFdy(vP)));
  vec4 c = plantPix(vL.x, vT, clamp(int(lod + 0.5), 0, min(int(pic.z) - 1, 6))); int left = int(pc.g.TREE.d[0].z) - vL.x; bool wood = vL.x >= 3 && vL.x <= 8 || palm(vL.y) && (left == 5 || left == 2);   // a palm: leaf, trunk and flat picture, at the end of the file
  if (!wood && vL.y < 15) { float n = distance(vP, pc.g.cam); if (n < 1.3) c.a *= smoothstep(0.25, 1.3, n + 0.35 * (fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715)))) - 0.5)); }   // nothing hangs in your face
  if (!wood) { float a = clamp((c.a - 0.45) / max(fwidth(c.a), 0.12) + 0.5, 0.0, 1.0); if (a < 0.04 + 0.92 * fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715))))) discard; }   // a half covered pixel is there in half of the frames
  vec3 alb = pow(c.rgb, vec3(2.2)), V = normalize(pc.g.cam - vP), S = pc.g.sun, N = normalize(vN); if (!gl_FrontFacing && wood) N = normalize(N + V * 0.2); float open = vO, far = distance(vP, pc.g.cam);
  if (!wood && palm(vL.y)) alb *= mix(vec3(0.80, 0.92, 0.85), vec3(1.15, 1.04, 0.85), vH.x) * vec3(0.46, 0.50, 0.50);
  else if (!wood && vL.y != 23 && (vL.y < 20 || vL.y > 22)) {   // the pictures come from many places: pull their greens together
    float grey = dot(alb, vec3(0.3, 0.6, 0.1)), bright = vL.y < 6 ? 1.05 : vL.y == 7 ? 0.46 : vL.y < 8 ? 0.66 : vL.y < 12 ? 0.52 : vL.y < 15 ? 0.50 : 0.80; alb = mix(alb, vec3(0.82, 1.10, 0.36) * grey, vL.y < 6 ? 0.35 : vL.y < 12 ? 0.75 : 0.5) * mix(vec3(0.78, 0.90, 0.80), vec3(1.22, 1.06, 0.82), vH.x) * bright; }
  if (wood && vL.x <= 4) { float grey = dot(alb, vec3(0.3, 0.6, 0.1)); alb = mix(alb, vec3(1.06, 1.0, 0.88) * grey, 0.65) * (vL.x == 3 ? 1.7 : 0.85); }
  if (MAP == 2) alb *= mix(vec3(1.0), vec3(0.40, 0.47, 0.50), smoothstep(60.0, 120.0, far));   // far crowns are flat pictures without the shade between the leaves
  vec2 lit = landLight(vP.xz);   // a tree in a mountain's shadow, or deep in a valley
  float sun = 0.0, through = 0.0; if (S.y > 0.01) {
    float v = far < 45.0 ? treeShadeAt(vP, kind < 8 ? 0.55 : 0.10) : treeShade1(vP, kind < 8 ? 0.8 : 0.2); if (MAP == 2 ? kind < 12 : vP.x > 115.0) v = 0.35 + 0.65 * open; if (kind >= 12) v *= 0.45 + 0.55 * open; v *= lit.x;
    float d = dot(N, S); sun = v * (wood ? max(d, 0.0) : clamp((d + 0.35) / 1.35, 0.0, 1.0)); if (!wood) through = v * (0.25 + 0.75 * max(-d, 0.0)) * (0.35 + 0.65 * pow(max(dot(-V, S), 0.0), 3.0));
  }
  float sky = (0.30 + 0.70 * open) * (0.60 + 0.40 * N.y); if (kind < 8) sky *= 0.65 + 0.35 * smoothstep(0.0, 6.0, vP.y - vH.w); sky *= lit.y;
  vec3 col = alb / PI * (sunlight() * sun + ambient() * sky + flatColour(vec3(0.3, 0.0, 0.6)) * (sunlight() * max(S.y, 0.0) * 0.5 + ambient()) * 0.5 * max(0.0, 0.5 - 0.5 * N.y)); col += alb * vec3(1.15, 1.25, 0.45) / PI * sunlight() * through * 0.60;
  if (!wood) { vec3 H = normalize(S + V); col += sunlight() * sun * 0.018 * pow(max(dot(N, H), 0.0), 18.0); }
  o = vec4(finish(col, vP), 1.0);
}
