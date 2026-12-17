// AtomicsVoxelEngine native — OpenGL 4.5 deferred renderer (port of the web pipeline):
// G-buffer -> SSAO -> blur -> lighting with contact shadows -> overlays. GPU props drawn with
// glDrawElementsIndirect, transforms read straight from the physics SSBO.
#pragma once
#include "gpuprof.h"
#include <functional>
#include "glload.h"
#include "mathx.h"
#include "surfacenets.h"
#include "materials.h"
#include <string>
#include <vector>

struct GpuMesh { GLuint vao = 0, vbo = 0, ibo = 0; int count = 0, nv = 0; };

inline GLuint compileProgram(const char* vs, const char* fs, std::string& err) {
  auto sh = [&](GLenum t, const char* s) -> GLuint {
    GLuint o = glCreateShader(t); glShaderSource(o, 1, &s, nullptr); glCompileShader(o); GLint ok; glGetShaderiv(o, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[4096]; glGetShaderInfoLog(o, 4096, nullptr, log); err += log; } return o;
  };
  GLuint p = glCreateProgram(), a = sh(GL_VERTEX_SHADER, vs), b = sh(GL_FRAGMENT_SHADER, fs);
  glAttachShader(p, a); glAttachShader(p, b); glLinkProgram(p); glDeleteShader(a); glDeleteShader(b);
  GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok); if (!ok) { char log[4096]; glGetProgramInfoLog(p, 4096, nullptr, log); err += log; glDeleteProgram(p); return 0; }
  return p;
}

static const char* FS_VS = R"(#version 450
out vec2 vUv; void main(){ vec2 p = vec2(float((gl_VertexID<<1)&2), float(gl_VertexID&2)); vUv = p; gl_Position = vec4(p*2.0-1.0, 0.0, 1.0); })";
static const char* GB_VS = R"(#version 450
layout(location=0) in vec4 aPos; layout(location=1) in vec4 aNrm;
uniform mat4 uModel, uView, uProj; uniform mat3 uNrmM; uniform vec3 uPal[64]; uniform vec3 uTexOrg;
out vec3 vN; out vec3 vCol; out vec3 vW; out vec3 vNw; flat out int vMat;
void main(){ vec3 lp = aPos.xyz*(1.0/1024.0) - 1.0; vec4 wp = uModel*vec4(lp,1.0); vNw = uNrmM*aNrm.xyz; vN = mat3(uView)*vNw; vMat = int(aPos.w+0.5); vCol = uPal[vMat];
  vW = wp.xyz + uTexOrg; gl_Position = uProj*uView*wp; })";
static const char* INST_VS = R"(#version 450
layout(location=0) in vec4 aPos; layout(location=1) in vec4 aNrm;
layout(std430, binding = 0) readonly buffer Bod { vec4 bod[]; };
layout(std430, binding = 16) readonly buffer List { uint list[]; };
uniform mat4 uView, uProj; uniform vec3 uCom, uOrigin, uVoxM; uniform vec3 uPal[64]; uniform vec3 uTints[16]; uniform uint uListBase;
out vec3 vN; out vec3 vCol; out vec3 vW; out vec3 vNw; flat out int vMat;
vec3 qrot(vec4 q, vec3 v){ return v + 2.0*cross(q.xyz, cross(q.xyz, v) + q.w*v); }
void main(){ uint b = list[uListBase + uint(gl_InstanceID)]; vec4 P = bod[b*4u], Qt = bod[b*4u+1u];
  vec3 lp = (aPos.xyz*(1.0/1024.0) - 1.0)*uVoxM.x - uCom; vec3 wp = P.xyz - uOrigin + qrot(Qt, lp);
  vN = mat3(uView)*qrot(Qt, aNrm.xyz); vCol = uPal[int(aPos.w+0.5)] * uTints[int(mod(P.w, 16.0)+0.5)]; vW = vec3(0); vNw = vec3(0,1,0); vMat = 0; gl_Position = uProj*uView*vec4(wp,1.0); })";
static const char* GB_FS = R"(#version 450
in vec3 vN; in vec3 vCol; in vec3 vW; in vec3 vNw; flat in int vMat; uniform vec3 uTint;
uniform sampler2DArray uTex; uniform int uLayer[64]; uniform vec4 uTexInfo[8];   // per layer: mean colour, metres per tile
layout(location=0) out vec4 oAlb; layout(location=1) out vec4 oNrm;
void main(){ vec3 n = normalize(vN); vec3 col = vCol;
  int L = uLayer[vMat];
  if (L >= 0) {   // triplanar: the texture gives the detail, the material colour keeps the tone
    vec3 w = abs(normalize(vNw)); w = pow(w, vec3(4.0)); w /= (w.x + w.y + w.z);
    vec3 q = vW / uTexInfo[L].w;
    vec3 t = texture(uTex, vec3(q.zy, L)).rgb*w.x + texture(uTex, vec3(q.xz, L)).rgb*w.y + texture(uTex, vec3(q.xy, L)).rgb*w.z;
    col = vCol * mix(vec3(1.0), clamp(t / max(uTexInfo[L].rgb, vec3(0.02)), 0.0, 2.5), 0.7);
  }
  oAlb = vec4(col*uTint, 1.0); oNrm = vec4(n*0.5+0.5, 1.0); })";
#define AVE_COMMON R"(
uniform sampler2D uDepth; uniform mat4 uInvProj;
vec3 viewPos(vec2 uv){ float d = texture(uDepth, uv).r; vec4 c = uInvProj*vec4(uv*2.0-1.0, d*2.0-1.0, 1.0); return c.xyz/c.w; }
float hash12(vec2 p){ vec3 p3 = fract(vec3(p.xyx)*0.1031); p3 += dot(p3, p3.yzx+33.33); return fract((p3.x+p3.y)*p3.z); }
)"
static const char* SSAO_FS = "#version 450\nin vec2 vUv; out float oAO;\n" AVE_COMMON R"(
uniform sampler2D uNrm; uniform mat4 uProj; uniform vec3 uKernel[16]; uniform float uRadius;
void main(){ float d = texture(uDepth, vUv).r; if (d >= 1.0) { oAO = 1.0; return; }
  vec3 P = viewPos(vUv), N = normalize(texture(uNrm, vUv).xyz*2.0-1.0);
  float a = hash12(gl_FragCoord.xy)*6.2831853; vec3 rv = vec3(cos(a), sin(a), 0.37);
  vec3 T = normalize(rv - N*dot(rv, N)), B = cross(N, T); float occ = 0.0;
  for (int i = 0; i < 16; i++) { vec3 k = uKernel[i]; vec3 S = P + (T*k.x + B*k.y + N*k.z)*uRadius; vec4 c = uProj*vec4(S, 1.0); vec2 uv = c.xy/c.w*0.5+0.5;
    if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0) continue; float sz = viewPos(uv).z;
    float rc = smoothstep(0.0, 1.0, uRadius/max(abs(P.z-sz), 1e-4)); occ += (sz >= S.z+0.012 ? 1.0 : 0.0)*rc; }
  oAO = clamp(1.0 - occ/16.0, 0.0, 1.0); })";
static const char* BLUR_FS = R"(#version 450
in vec2 vUv; out float oAO; uniform sampler2D uAO; uniform vec2 uTexel;
void main(){ float s = 0.0; for (int x = -2; x < 2; x++) for (int y = -2; y < 2; y++) s += texture(uAO, vUv + (vec2(float(x), float(y))+0.5)*uTexel).r; oAO = s/16.0; })";
static const char* LIGHT_FS = "#version 450\nin vec2 vUv; out vec4 oCol;\n" AVE_COMMON R"(
uniform sampler2D uAlb, uNrm, uAO; uniform mat4 uProj; uniform mat3 uInvViewRot; uniform vec3 uLPos[3]; uniform vec3 uLCol[3]; uniform float uAOOn, uCSOn;
uniform vec3 uSunDir, uSunCol, uSkyZen, uSkyHor; uniform float uFogK, uScenery, uSkyBox; uniform sampler2D uSkyTex;
uniform sampler2D uShadow; uniform mat4 uLVP; uniform float uShadowOn, uShadowTexel, uShadowNormal;
float sunShadow(vec3 Pw, vec3 Nw){
  if (uShadowOn < 0.5) return 1.0;
  vec4 c = uLVP*vec4(Pw + Nw*uShadowNormal, 1.0); vec3 s = c.xyz*0.5 + 0.5;
  if (s.x < 0.0 || s.y < 0.0 || s.x > 1.0 || s.y > 1.0 || s.z > 1.0) return 1.0;
  float sum = 0.0;
  for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) sum += (texture(uShadow, s.xy + vec2(x, y)*uShadowTexel).r + 0.00025 < s.z) ? 0.0 : 1.0;
  float edge = smoothstep(0.0, 0.08, min(min(s.x, s.y), min(1.0 - s.x, 1.0 - s.y)));
  return mix(1.0, sum/9.0, edge);
}
vec3 dither(vec3 c){ return c + (hash12(gl_FragCoord.xy*1.7 + 3.1) - 0.5)/255.0; }
vec3 tonemap(vec3 c){ return c*(2.51*c+0.03)/(c*(2.43*c+0.59)+0.14); }
float vnoise(vec2 p){ vec2 i = floor(p), f = fract(p); f = f*f*(3.0-2.0*f);
  return mix(mix(hash12(i), hash12(i+vec2(1,0)), f.x), mix(hash12(i+vec2(0,1)), hash12(i+vec2(1,1)), f.x), f.y); }
float fbm(vec2 p){ float s = 0.0, a = 0.5; for (int i = 0; i < 5; i++) { s += a*vnoise(p); p = p*2.03 + 17.1; a *= 0.5; } return s; }
// the fake outside seen through the room's windows: a summer afternoon over rolling farmland
vec3 scenery(vec3 D){
  float az = atan(D.z, D.x), el = D.y;
  vec3 skyTop = vec3(0.16, 0.36, 0.78), skyHz = vec3(0.68, 0.80, 0.92);
  vec3 c = mix(skyHz, skyTop, pow(clamp(el, 0.0, 1.0), 0.5));
  vec3 sd = normalize(vec3(0.5, 0.35, 0.8)); float s = max(dot(D, sd), 0.0);
  c += vec3(1.0, 0.85, 0.6)*(pow(s, 900.0)*12.0 + pow(s, 12.0)*0.18);
  if (el > 0.0) { vec2 q = D.xz/(el + 0.12)*1.6; float cl = smoothstep(0.5, 0.78, fbm(q + vec2(3.0, 1.0)));
    c = mix(c, mix(vec3(1.0), vec3(0.72, 0.76, 0.84), smoothstep(0.6, 0.95, fbm(q*1.7))), cl*smoothstep(0.0, 0.08, el)*0.9); }
  float far = 0.035 + 0.05*fbm(vec2(az*3.0, 1.3)) + 0.02*fbm(vec2(az*11.0, 4.0));          // blue distant ridge
  float mid = 0.012 + 0.035*fbm(vec2(az*5.0 + 9.0, 2.0));                                   // green hills
  float trees = mid + 0.016*smoothstep(0.45, 0.75, fbm(vec2(az*38.0, 7.0)))*step(0.42, fbm(vec2(az*6.0, 3.0)));
  if (el < far) c = mix(vec3(0.42, 0.52, 0.62), skyHz, 0.45 - (far - el)*3.0);
  if (el < trees) { float tn = fbm(vec2(az*90.0, el*90.0)); c = mix(vec3(0.10, 0.20, 0.08), vec3(0.18, 0.32, 0.12), tn); }
  if (el < mid) { float g = fbm(vec2(az*24.0, el*160.0)); c = mix(vec3(0.30, 0.46, 0.16), vec3(0.46, 0.58, 0.22), g);
    c = mix(c, vec3(0.58, 0.66, 0.70), 0.12); }
  if (el < 0.0) { vec2 q = D.xz/max(-el, 0.004); float f1 = fbm(q*0.05);
    vec3 field = mix(vec3(0.34, 0.52, 0.16), vec3(0.62, 0.60, 0.26), step(0.55, fbm(floor(q*0.012)*3.1)));
    field *= 0.85 + 0.3*f1; field *= 0.92 + 0.08*step(0.5, fract(q.x*0.25));                 // crop rows
    float hedge = step(0.985, fract(q.x*0.012 + 0.3)) + step(0.985, fract(q.y*0.012));
    field = mix(field, vec3(0.12, 0.22, 0.08), clamp(hedge, 0.0, 1.0));
    c = mix(field, vec3(0.55, 0.64, 0.70), exp(-(-el)*30.0)*0.35); }
  return c*0.62;
}
vec3 skyColor(vec3 D){
  if (uSkyBox > 0.5) {   // equirectangular panorama; its sun (image centre) sits downrange (-z)
    float u = 0.5 + atan(D.x, -D.z) * 0.15915494, v = acos(clamp(D.y, -1.0, 1.0)) * 0.31830989;
    return textureGrad(uSkyTex, vec2(u, v), vec2(0.0), vec2(0.0)).rgb;
  }
  if (uScenery > 0.5) return scenery(D);
  float h = clamp(D.y, -1.0, 1.0);
  vec3 c = mix(uSkyHor, uSkyZen, pow(clamp(h, 0.0, 1.0), 0.55));
  c = mix(uSkyHor*0.62, c, smoothstep(-0.10, 0.04, h));
  float sd = max(dot(D, uSunDir), 0.0);
  c += uSunCol*(pow(sd, 1600.0)*16.0 + pow(sd, 26.0)*0.05);
  return c;
}
float contactShadow(vec3 P, vec3 L, float maxD){ float j = hash12(gl_FragCoord.xy+17.0);
  for (int i = 0; i < 16; i++) { float t = maxD*(float(i)+j)/16.0; vec3 S = P + L*t; vec4 c = uProj*vec4(S, 1.0); vec2 uv = c.xy/c.w*0.5+0.5;
    if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0) return 1.0; float dz = viewPos(uv).z - S.z; if (dz > 0.002 && dz < 0.10) return mix(0.25, 1.0, t/maxD); }
  return 1.0; }
void main(){ float d = texture(uDepth, vUv).r;
  vec3 D = normalize(uInvViewRot * normalize((uInvProj*vec4(vUv*2.0-1.0, 1.0, 1.0)).xyz));
  vec3 col;
  if (d >= 1.0) { gl_FragDepth = 1.0; col = skyColor(D); }
  else {
    gl_FragDepth = d; vec3 P = viewPos(vUv), N = normalize(texture(uNrm, vUv).xyz*2.0-1.0); vec3 alb = pow(texture(uAlb, vUv).rgb, vec3(2.2));
    float ao = mix(1.0, texture(uAO, vUv).r, uAOOn); vec3 Nw = uInvViewRot*N; vec3 V = normalize(-P);
    vec3 amb = mix(vec3(0.09, 0.085, 0.08), vec3(0.30, 0.37, 0.48), Nw.y*0.5+0.5);
    col = alb*amb*ao;
    vec3 Ls = transpose(uInvViewRot)*uSunDir; float ndl = max(dot(N, Ls), 0.0);
    if (ndl > 0.0) {
      float sh = (uCSOn > 0.5) ? contactShadow(P + N*0.01, Ls, 0.55) : 1.0;
      sh = min(sh, sunShadow(uInvViewRot*P, Nw));
      vec3 H = normalize(Ls + V); float sp = pow(max(dot(N, H), 0.0), 64.0)*0.25;
      col += (alb*ndl + sp*ndl)*uSunCol*sh*mix(1.0, ao, 0.3);
    }
    for (int i = 0; i < 3; i++) { vec3 Lv = uLPos[i]-P; float dist = length(Lv); vec3 L = Lv/dist; float ndl2 = max(dot(N, L), 0.0); if (ndl2 <= 0.0) continue;
      float att = 1.0/(1.0+0.22*dist*dist); float sh = (uCSOn > 0.5 && ndl2 > 0.12) ? contactShadow(P + N*(0.006+0.0004*-P.z), L, min(0.3, dist*0.6)) : 1.0;
      vec3 H = normalize(L+V); float sp = pow(max(dot(N, H), 0.0), 48.0)*0.10; col += (alb*ndl2 + sp*ndl2)*uLCol[i]*att*sh*mix(1.0, ao, 0.4); }
    float wet = clamp((1.0 - texture(uAlb, vUv).a)*2.0, 0.0, 1.0);   // freshly wet sand mirrors the sky (terrain.h)
    if (wet > 0.0) { vec3 R = uInvViewRot*reflect(-V, N); R.y = abs(R.y); col = mix(col, mix(uSkyHor, uSkyZen, pow(R.y, 0.55)), (0.02 + 0.6*pow(1.0 - max(dot(N, V), 0.0), 5.0))*wet); col += uSunCol*pow(max(dot(N, normalize(Ls + V)), 0.0), 260.0)*0.5*wet; }
    float fog = 1.0 - exp(-pow(length((uInvViewRot*P).xz)*uFogK, 2.0));   // horizontal distance: high views keep the ground
    col = mix(col, uSkyHor*0.92, fog);
  }
  col = tonemap(col); oCol = vec4(dither(pow(clamp(col, 0.0, 1.0), vec3(1.0/2.2))), 1.0); })";

static const char* WATER_VS = R"(#version 450
out vec2 vUv; void main(){ vec2 p = vec2(float((gl_VertexID<<1)&2), float(gl_VertexID&2)); vUv = p; gl_Position = vec4(p*2.0-1.0, 0.0, 1.0); })";
static const char* WATER_FS = "#version 450\nin vec2 vUv; out vec4 oCol;\n" AVE_COMMON R"(
uniform mat3 uInvViewRot; uniform mat4 uView, uProj;
uniform vec3 uCamPos, uSunDir, uSunCol, uSkyHor, uDeep, uShallow;
uniform float uWaterY, uTime, uFogK, uThickScale; uniform vec3 uOrigin;
uniform sampler2D uSkyTex, uRefr; uniform float uSkyBox, uRefrOn, uPoolOn, uPoolY; uniform vec4 uPoolRect;   // pool: camera-relative x0 z0 x1 z1
uniform float uSimOn; uniform vec4 uSimRect;   // simulated sea window (seawater.h), camera-relative x0 z0 x1 z1: drawn there instead
vec3 tonemap(vec3 c){ return c*(2.51*c+0.03)/(c*(2.43*c+0.59)+0.14); }
vec3 skyDir(vec3 D){
  if (uSkyBox > 0.5) { float u = 0.5 + atan(D.x, -D.z)*0.15915494, v = acos(clamp(D.y, -1.0, 1.0))*0.31830989; return textureLod(uSkyTex, vec2(u, v), 2.0).rgb; }
  return uSkyHor*0.92;
}
float wn(vec2 p){ return sin(p.x) * sin(p.y); }
void main(){
  // ray/plane intersection: the sea has no geometry, so it has no visible edge; the pool is a rectangle at its own level
  vec3 Dr = normalize(uInvViewRot * normalize((uInvProj*vec4(vUv*2.0-1.0, 1.0, 1.0)).xyz));
  float t = 1e30, amp = 1.0;
  if (Dr.y < -0.0004) { float t1 = (uWaterY - uCamPos.y) / Dr.y; if (t1 > 0.0) t = t1; }
  if (uPoolOn > 0.5 && Dr.y < -0.0004) {
    float t2 = (uPoolY - uCamPos.y) / Dr.y; vec3 Q = uCamPos + Dr*t2;
    if (t2 > 0.0 && t2 < t && Q.x > uPoolRect.x && Q.x < uPoolRect.z && Q.z > uPoolRect.y && Q.z < uPoolRect.w) { t = t2; amp = 0.35; }
  }
  if (t > 1e29) discard;
  vec3 P = uCamPos + Dr*t;
  if (uSimOn > 0.5 && amp > 0.5 && P.x > uSimRect.x && P.x < uSimRect.z && P.z > uSimRect.y && P.z < uSimRect.w) discard;
  vec4 cp = uProj*uView*vec4(P, 1.0);
  gl_FragDepth = clamp(cp.z/cp.w*0.5+0.5, 0.0, 1.0);
  vec3 V = normalize(uCamPos - P);
  vec2 p = P.xz + uOrigin.xz;
  float dist = length(P - uCamPos);
  // waves: two long swells plus fine ripples (fine ones fade with distance)
  float w1 = sin(p.x*0.9 + uTime*0.8)*0.6 + sin(p.x*2.4 + uTime*1.4) + sin(p.x*1.3 - p.y*2.1 + uTime*1.05);
  float w2 = sin(p.y*0.7 - uTime*0.6)*0.6 + sin(p.y*2.2 - uTime*1.2) + sin(p.y*1.5 + p.x*2.4 - uTime*0.9);
  float fine = exp(-dist*0.04);
  float r1 = (sin(p.x*7.3 + p.y*3.1 + uTime*2.6) + sin(p.x*-4.7 + p.y*8.9 + uTime*3.1)) * fine, r2 = (sin(p.y*6.9 - p.x*2.7 + uTime*2.2) + sin(p.y*-5.3 + p.x*7.7 + uTime*2.9)) * fine;
  vec3 N = normalize(vec3((w1*0.03 + r1*0.012)*amp, 1.0, (w2*0.03 + r2*0.012)*amp));
  float fres = 0.02 + 0.98*pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 5.0);
  // water thickness from the scene depth behind the surface
  float dWater = length((uView*vec4(P, 1.0)).xyz);
  float dz = texture(uDepth, vUv).r;
  float dScene = dz >= 1.0 ? 1e4 : length(viewPos(vUv));
  float thick = clamp((dScene - dWater) * max(-Dr.y, 0.08) * uThickScale, 0.0, 3.0);
  // body colour by depth, sky reflection, sun glint
  vec3 body = mix(uShallow, uDeep, smoothstep(0.0, 1.6, thick));
  vec3 refl = skyDir(reflect(-V, N));
  vec3 H = normalize(uSunDir + V);
  vec3 spec = uSunCol*pow(max(dot(N, H), 0.0), 380.0)*2.5;
  // shoreline foam: thin water, broken up by moving noise
  float fn = wn(p*3.1 + vec2(uTime*0.35, uTime*0.2)) * 0.5 + wn(p*7.3 - vec2(uTime*0.25, -uTime*0.4)) * 0.5;
  float foam = smoothstep(0.12, 0.0, thick) * smoothstep(-0.2, 0.6, fn) * (1.0 - amp*0.0);
  vec3 surf = tonemap(body*0.6 + refl*fres + spec);
  surf = pow(clamp(surf, 0.0, 1.0), vec3(1.0/2.2));
  vec3 col;
  if (uRefrOn > 0.5) {   // refraction: the lit scene behind, bent by the waves and tinted by the water
    vec2 off = N.xz * 0.045 * clamp(thick*3.0, 0.0, 1.0) / max(dist*0.15, 1.0);
    float dz2 = texture(uDepth, vUv + off).r; if (dz2 < cp.z/cp.w*0.5+0.5) off = vec2(0.0);   // nothing in front of the surface bleeds in
    vec3 behind = texture(uRefr, vUv + off).rgb;
    vec3 tint = pow(clamp(tonemap(uShallow*2.2), 0.0, 1.0), vec3(1.0/2.2));
    float absorb = 1.0 - exp(-thick*1.6);
    vec3 under = mix(behind * mix(vec3(1.0), tint, 0.55), pow(clamp(tonemap(body), 0.0, 1.0), vec3(1.0/2.2)), absorb);
    col = mix(under, surf, clamp(fres*1.15, 0.0, 1.0)) + spec*0.0;
    col += pow(clamp(spec, 0.0, 4.0), vec3(1.0/2.2))*0.35;
  } else col = surf;
  col = mix(col, vec3(0.92, 0.95, 0.97), foam*0.85);
  float fog = 1.0 - exp(-pow(length(P.xz - uCamPos.xz)*uFogK, 2.0));
  col = mix(col, pow(clamp(tonemap(skyDir(normalize(vec3(Dr.x, 0.02, Dr.z)))), 0.0, 1.0), vec3(1.0/2.2)), fog);
  float a = uRefrOn > 0.5 ? smoothstep(0.0, 0.025, thick) : mix(mix(0.45, 0.88, smoothstep(0.0, 0.32, thick)), 1.0, max(fog, fres*0.5)) * smoothstep(0.0, 0.045, thick);
  oCol = vec4(col, max(a, fog)); })";

// ---- water surfaces: one shading function (view space) for the voxel-water mesh and the screen-space fluid
#define WATER_SHADE R"(
uniform vec3 uLPosV, uLColW, uRefl, uDeep, uShallow; uniform float uWTime;
vec3 tonemapW(vec3 c){ return c*(2.51*c+0.03)/(c*(2.43*c+0.59)+0.14); }
vec4 waterShade(vec3 P, vec3 N, float thick){
  vec3 V = normalize(-P); if (dot(N, V) < 0.0) N = -N;
  float fres = 0.04 + 0.96*pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 5.0);
  vec3 col = mix(uShallow, uDeep, smoothstep(0.0, 0.25, thick));
  vec3 L = uLPosV - P; float dl = length(L); L /= dl; vec3 H = normalize(L + V);
  col = col*(0.35 + 0.65*max(dot(N, L), 0.0)*uLColW*0.5);
  col = mix(col, uRefl, fres);
  col += uLColW*pow(max(dot(N, H), 0.0), 180.0)*1.6;
  float a = clamp(mix(0.38, 0.92, smoothstep(0.0, 0.2, thick)) + fres*0.5, 0.0, 1.0);
  return vec4(pow(clamp(tonemapW(col), 0.0, 1.0), vec3(1.0/2.2)), a);
})"
static const char* WMESH_VS = R"(#version 450
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aN; uniform mat4 uView, uProj; uniform vec3 uOrigin; out vec3 vP, vN, vW;
void main(){ vec3 p = aPos - uOrigin; vW = aPos; vec4 v = uView*vec4(p, 1.0); vP = v.xyz; vN = mat3(uView)*aN; gl_Position = uProj*v; })";
static const char* WMESH_FS = "#version 450\nin vec3 vP, vN, vW; out vec4 oCol;\n" AVE_COMMON WATER_SHADE R"(
uniform vec2 uSize; uniform mat4 uView;
void main(){
  vec2 uv = gl_FragCoord.xy/uSize; float dz = texture(uDepth, uv).r; float dScene = dz >= 1.0 ? 1e4 : length(viewPos(uv));
  float thick = max(dScene - length(vP), 0.0);
  float w1 = sin(vW.x*31.0 + uWTime*2.2) + sin(vW.x*17.0 - vW.z*23.0 + uWTime*1.7), w2 = sin(vW.z*29.0 - uWTime*2.0) + sin(vW.z*19.0 + vW.x*21.0 - uWTime*1.4);
  vec3 N = normalize(normalize(vN) + mat3(uView)*vec3(w1, 0.0, w2)*0.02);
  oCol = waterShade(vP, N, thick); oCol.a *= smoothstep(0.0, 0.006, thick); })";
// voxel water top surface from a heightfield texture: one instanced quad per 2 cm column, corners averaged over the
// wet neighbours (same rule as the CPU mesh), normals from the corner slopes. Dry columns collapse to a clipped point.
static const char* WHF_VS = R"(#version 450
layout(std430, binding = 7) readonly buffer Surf { uint surf[]; };   // surface in 1/256 cell, 0xFFFF = dry
uniform vec2 uNf; uniform vec3 uHFO; uniform float uCell; uniform mat4 uView, uProj; uniform vec3 uOrigin; out vec3 vP, vN, vW;
ivec2 uN;
float hf(ivec2 c){ uint s = surf[c.x + uN.x*c.y] & 0xFFFFu; return s == 0xFFFFu ? -1.0 : float(s)/256.0*uCell; }
float corner(ivec2 g){ float s = 0.0, n = 0.0;
  for (int dz = -1; dz <= 0; dz++) for (int dx = -1; dx <= 0; dx++) { ivec2 c = g + ivec2(dx, dz); if (c.x < 0 || c.y < 0 || c.x >= uN.x || c.y >= uN.y) continue;
    float h = hf(c); if (h >= 0.0) { s += h; n += 1.0; } }
  return n > 0.0 ? s/n : -1.0; }
void main(){
  uN = ivec2(uNf + 0.5);
  ivec2 cell = ivec2(gl_InstanceID % uN.x, gl_InstanceID / uN.x);
  float hc = hf(cell); if (hc < 0.0) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); vP = vN = vW = vec3(0.0); return; }
  const ivec2 cv[6] = ivec2[6](ivec2(0,0), ivec2(0,1), ivec2(1,1), ivec2(0,0), ivec2(1,1), ivec2(1,0));
  ivec2 g = cell + cv[gl_VertexID];
  float h = corner(g); if (h < 0.0) h = hc;
  float hx0 = corner(g - ivec2(1,0)), hx1 = corner(g + ivec2(1,0)), hz0 = corner(g - ivec2(0,1)), hz1 = corner(g + ivec2(0,1));
  if (hx0 < 0.0) hx0 = h; if (hx1 < 0.0) hx1 = h; if (hz0 < 0.0) hz0 = h; if (hz1 < 0.0) hz1 = h;
  vec3 n = normalize(vec3((hx0 - hx1)/(2.0*uCell), 1.0, (hz0 - hz1)/(2.0*uCell)));
  vec3 wp = uHFO + vec3(float(g.x)*uCell, h, float(g.y)*uCell);
  vW = wp; vec4 v = uView*vec4(wp - uOrigin, 1.0); vP = v.xyz; vN = mat3(uView)*n; gl_Position = uProj*v; })";
// falling voxel water: one exposed cell face per instance, top corners averaged over the neighbouring wet cells
static const char* WFACE_VS = R"(#version 450
layout(std430, binding = 0) readonly buffer Cells { uint m[]; };
layout(std430, binding = 1) readonly buffer Solid { uint sol[]; };
layout(std430, binding = 9) readonly buffer Faces { uint face[]; };
uniform ivec4 uG; uniform vec3 uHFO, uOrigin; uniform float uCell; uniform mat4 uView, uProj; out vec3 vP, vN, vW;   // uG: cells x, y, z, face capacity
int at(ivec3 c){ uint i = uint(c.x + uG.x*(c.z + uG.z*c.y)); return int((m[i >> 2] >> (8u*(i & 3u))) & 255u); }
bool so(ivec3 c){ uint i = uint(c.x + uG.x*(c.z + uG.z*c.y)); return ((sol[i >> 5] >> (i & 31u)) & 1u) == 1u; }
bool wetAt(ivec3 c){ return c.y < uG.y && at(c) > 0; }
float top(ivec3 c, int dx, int dz){ float s = 0.0, n = 0.0;   // height of the corner (dx, dz) of this cell's top, in cells
  for (int b = -1; b <= 0; b++) for (int a = -1; a <= 0; a++) { ivec3 q = c + ivec3(dx + a, 0, dz + b); if (q.x < 0 || q.z < 0 || q.x >= uG.x || q.z >= uG.z || so(q)) continue;
    s += wetAt(q) && wetAt(q + ivec3(0, 1, 0)) ? 1.0 : float(at(q))/255.0; n += 1.0; }
  return n > 0.0 ? s/n : float(at(c))/255.0; }
void main(){
  if (gl_InstanceID >= uG.w) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); vP = vN = vW = vec3(0.0); return; }
  uint f = face[gl_InstanceID], i = f >> 3; int k = int(f & 7u); ivec3 c = ivec3(int(i) % uG.x, int(i)/(uG.x*uG.z), (int(i)/uG.x) % uG.z);
  const vec2 Q[6] = vec2[6](vec2(0,0), vec2(0,1), vec2(1,1), vec2(0,0), vec2(1,1), vec2(1,0)); vec2 q = Q[gl_VertexID];
  bool open = !wetAt(c + ivec3(0, 1, 0)); vec3 p, n;
  if (k == 0) { float h = top(c, int(q.x), int(q.y)); p = vec3(q.x, h, q.y);
    n = normalize(vec3(top(c, 0, int(q.y)) - top(c, 1, int(q.y)), 1.0, top(c, int(q.x), 0) - top(c, int(q.x), 1))); }
  else if (k == 1) { p = vec3(q.x, 0.0, q.y); n = vec3(0, -1, 0); }
  else { ivec2 s = k == 2 ? ivec2(0, int(q.x)) : k == 3 ? ivec2(1, int(q.x)) : k == 4 ? ivec2(int(q.x), 0) : ivec2(int(q.x), 1);
    p = vec3(s.x, q.y > 0.5 ? (open ? top(c, s.x, s.y) : 1.0) : 0.0, s.y); n = k == 2 ? vec3(-1,0,0) : k == 3 ? vec3(1,0,0) : k == 4 ? vec3(0,0,-1) : vec3(0,0,1); }
  vec3 wp = uHFO + (vec3(c) + p)*uCell; vW = wp; vec4 v = uView*vec4(wp - uOrigin, 1.0); vP = v.xyz; vN = mat3(uView)*n; gl_Position = uProj*v; })";
static const char* GLASS_FS = R"(#version 450
in vec3 vP, vN, vW; out vec4 oCol;
void main(){ vec3 V = normalize(-vP), N = normalize(vN); if (dot(N, V) < 0.0) N = -N;
  float fr = pow(1.0 - max(dot(N, V), 0.0), 4.0);
  float streak = smoothstep(0.92, 1.0, sin((vW.x + vW.z)*5.0 + vW.y*9.0)*0.5 + 0.5)*0.10;   // faint diagonal reflections
  float smudge = fract(sin(dot(floor(vW*40.0), vec3(12.9, 78.2, 37.7)))*43758.5)*0.015;
  oCol = vec4(vec3(0.86, 0.94, 0.97), clamp(0.035 + fr*0.5 + streak + smudge, 0.0, 0.85)); })";
static const char* FLUIDP_VS = R"(#version 450
layout(std430, binding = 20) readonly buffer FP { vec4 fp[]; };
uniform mat4 uView, uProj; uniform vec3 uOrigin; uniform float uR, uViewH; out vec3 vC;
void main(){ vec4 v = uView*vec4(fp[gl_VertexID].xyz - uOrigin, 1.0); vC = v.xyz; gl_Position = uProj*v; gl_PointSize = clamp(2.0*uR*uProj[1][1]*uViewH*0.5/gl_Position.w, 1.0, 128.0); })";
static const char* FLUIDD_FS = R"(#version 450
in vec3 vC; uniform mat4 uProj; uniform float uR, uThick; out float oD;
void main(){ vec2 q = gl_PointCoord*2.0-1.0; q.y = -q.y; float r2 = dot(q, q); if (r2 > 1.0) discard; float nz = sqrt(1.0 - r2);
  if (uThick > 0.5) { oD = 2.0*uR*nz; return; }
  vec3 P = vC + vec3(q, nz)*uR; vec4 c = uProj*vec4(P, 1.0); gl_FragDepth = c.z/c.w*0.5+0.5; oD = -P.z; })";
static const char* FLUIDB_FS = R"(#version 450
in vec2 vUv; uniform sampler2D uD; uniform vec2 uDir; uniform float uFall; out float oD;
void main(){ float c = texture(uD, vUv).r; if (c > 1e3) { oD = c; return; } float s = 0.0, ws = 0.0;
  for (int i = -10; i <= 10; i++) { float d = texture(uD, vUv + uDir*float(i)).r; if (d > 1e3) continue; float w = exp(-float(i*i)/40.0)*exp(-(d-c)*(d-c)*uFall); s += d*w; ws += w; }
  oD = s/ws; })";
static const char* FLUIDC_FS = "#version 450\nin vec2 vUv; out vec4 oCol;\n" AVE_COMMON WATER_SHADE R"(
uniform sampler2D uFD, uFT; uniform mat4 uProj; uniform vec2 uTexel;
vec3 P_at(vec2 uv){ float d = texture(uFD, uv).r; vec4 r = uInvProj*vec4(uv*2.0-1.0, 1.0, 1.0); vec3 v = r.xyz/r.w; return v*(d/-v.z); }
void main(){ float d = texture(uFD, vUv).r; if (d > 1e3) discard;
  vec3 P = P_at(vUv); float dz = texture(uDepth, vUv).r; if (dz < 1.0 && -viewPos(vUv).z < d - 0.01) discard;
  vec3 ddx = P_at(vUv + vec2(uTexel.x, 0)) - P, ddx2 = P - P_at(vUv - vec2(uTexel.x, 0)); if (abs(ddx2.z) < abs(ddx.z)) ddx = ddx2;
  vec3 ddy = P_at(vUv + vec2(0, uTexel.y)) - P, ddy2 = P - P_at(vUv - vec2(0, uTexel.y)); if (abs(ddy2.z) < abs(ddy.z)) ddy = ddy2;
  vec3 N = normalize(cross(ddx, ddy));
  float thick = texture(uFT, vUv).r;
  oCol = waterShade(P, N, thick*0.6);
  vec4 c = uProj*vec4(P, 1.0); gl_FragDepth = c.z/c.w*0.5+0.5; })";
static const char* LINE_VS = R"(#version 450
layout(location=0) in vec3 aPos; uniform mat4 uVP; uniform float uPt; void main(){ gl_Position = uVP*vec4(aPos,1.0); gl_PointSize = clamp(uPt/gl_Position.w, 1.0, 48.0); })";
static const char* LINE_FS = R"(#version 450
uniform vec4 uColor; uniform float uRound; out vec4 o; void main(){ if (uRound > 0.5) { vec2 q = gl_PointCoord*2.0-1.0; float r = dot(q,q); if (r > 1.0) discard; o = vec4(uColor.rgb*(1.0-0.5*r), uColor.a); } else o = uColor; })";

static const char* SH_VS = R"(#version 450
layout(location=0) in vec4 aPos; uniform mat4 uModel, uLVP; void main(){ vec3 lp = aPos.xyz*(1.0/1024.0) - 1.0; gl_Position = uLVP*(uModel*vec4(lp, 1.0)); })";
static const char* SH_FS = R"(#version 450
void main(){})";
// alpha-tested foliage: real model triangles with their leaf-card masks (float pos3, nrm3, uv2, palette id)
static const char* FOL_VS = R"(#version 450
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec3 aUvM;
uniform mat4 uModel, uView, uProj; uniform mat3 uNrmM; uniform vec3 uPal[64];
out vec3 vN; out vec3 vCol; out vec2 vUv;
void main(){ vec4 wp = uModel*vec4(aPos,1.0); vN = mat3(uView)*(uNrmM*aNrm); vCol = uPal[int(aUvM.z+0.5)]; vUv = aUvM.xy; gl_Position = uProj*uView*wp; })";
static const char* FOL_FS = R"(#version 450
in vec3 vN; in vec3 vCol; in vec2 vUv; uniform sampler2D uMask; uniform float uMasked;
layout(location=0) out vec4 oAlb; layout(location=1) out vec4 oNrm;
void main(){ if (uMasked > 0.5 && texture(uMask, vUv).r < 0.5) discard;
  vec3 n = normalize(vN); if (!gl_FrontFacing) n = -n;
  float v = 0.88 + 0.24*fract(sin(dot(floor(vUv*7.0), vec2(12.9898,78.233)))*43758.5453)*uMasked;   // leaf to leaf colour variation
  oAlb = vec4(vCol*v, 1.0); oNrm = vec4(n*0.5+0.5, 1.0); })";
static const char* FOLSH_VS = R"(#version 450
layout(location=0) in vec3 aPos; layout(location=2) in vec3 aUvM; uniform mat4 uLVP, uModel; out vec2 vUv;
void main(){ vUv = aUvM.xy; gl_Position = uLVP*uModel*vec4(aPos,1.0); })";
static const char* FOLSH_FS = R"(#version 450
in vec2 vUv; uniform sampler2D uMask; uniform float uMasked;
void main(){ if (uMasked > 0.5 && texture(uMask, vUv).r < 0.5) discard; })";
// one draw part per material: its triangles and (for leaf cards) the alpha mask
struct FoliagePart { GLuint vao = 0, vbo = 0, tex = 0; int count = 0; bool masked = false; };
struct FoliageMesh { std::vector<FoliagePart> parts; };
struct FoliageDraw { FoliageMesh* m; float model[16]; float nrm[9]; float c[3]; float r; };
// textured static meshes (sandbox terrain and props): triplanar PBR albedo + normal maps, procedural terrain layers
static const char* SB_VS = R"(#version 450
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm; layout(location=2) in vec3 aUvM;
uniform mat4 uModel, uView, uProj; uniform mat3 uNrmM; uniform vec3 uTexOrg; uniform float uEyeY;
out vec3 vW; out vec3 vNw; out float vY; flat out int vMat;
void main(){ vec4 wp = uModel*vec4(aPos,1.0); vNw = uNrmM*aNrm; vMat = int(aUvM.z+0.5); vW = wp.xyz + uTexOrg; vY = wp.y + uEyeY; gl_Position = uProj*uView*wp; })";
static const char* SB_FS = R"(#version 450
in vec3 vW; in vec3 vNw; in float vY; flat in int vMat;
uniform sampler2DArray uTex, uNrmTex; uniform int uLayer[64]; uniform vec4 uTexInfo[8]; uniform mat4 uView; uniform float uWaterY;
layout(location=0) out vec4 oAlb; layout(location=1) out vec4 oNrm;
vec3 W3; vec3 Q;
void tri(int L, vec3 N, out vec3 alb, out vec3 nrm) {
  vec3 q = vW / uTexInfo[L].w;
  alb = texture(uTex, vec3(q.zy, L)).rgb*W3.x + texture(uTex, vec3(q.xz, L)).rgb*W3.y + texture(uTex, vec3(q.xy, L)).rgb*W3.z;
  vec3 tx = texture(uNrmTex, vec3(q.zy, L)).xyz*2.0-1.0, ty = texture(uNrmTex, vec3(q.xz, L)).xyz*2.0-1.0, tz = texture(uNrmTex, vec3(q.xy, L)).xyz*2.0-1.0;
  vec3 nx = vec3(tx.xy + N.zy, abs(tx.z)*N.x), ny = vec3(ty.xy + N.xz, abs(ty.z)*N.y), nz = vec3(tz.xy + N.xy, abs(tz.z)*N.z);   // whiteout blend
  nrm = normalize(nx.zyx*W3.x + ny.xzy*W3.y + nz*W3.z);
}
float vn(vec2 p){ vec2 i = floor(p), f = fract(p); f = f*f*(3.0-2.0*f);
  float a = fract(sin(dot(i, vec2(127.1,311.7)))*43758.5), b = fract(sin(dot(i+vec2(1,0), vec2(127.1,311.7)))*43758.5), c = fract(sin(dot(i+vec2(0,1), vec2(127.1,311.7)))*43758.5), d = fract(sin(dot(i+vec2(1,1), vec2(127.1,311.7)))*43758.5);
  return mix(mix(a,b,f.x), mix(c,d,f.x), f.y); }
void main(){
  vec3 N = normalize(vNw); W3 = pow(abs(N), vec3(4.0)); W3 /= (W3.x+W3.y+W3.z);
  vec3 alb, nrm;
  if (vMat == 0) {   // terrain: sand on the shore, grass above, rock on steep ground, dirt patches
    vec3 aS, nS, aG, nG, aR, nR, aD, nD; tri(0, N, aS, nS); tri(1, N, aG, nG); tri(2, N, aR, nR); tri(3, N, aD, nD);
    float n1 = vn(vW.xz*0.11), n2 = vn(vW.xz*0.37 + 5.0);
    float grass = smoothstep(0.55, 1.25, vY + (n1-0.5)*0.8);
    float rock = smoothstep(0.8, 0.62, N.y + (n2-0.5)*0.08);
    float dirt = grass * smoothstep(0.62, 0.8, n1*0.7 + n2*0.3);
    alb = mix(aS, aG, grass); nrm = normalize(mix(nS, nG, grass));
    alb = mix(alb, aD, dirt*0.8); nrm = normalize(mix(nrm, nD, dirt*0.8));
    alb = mix(alb, aR, rock); nrm = normalize(mix(nrm, nR, rock));
    float wet = smoothstep(uWaterY + 0.5, uWaterY + 0.05, vY); alb *= mix(1.0, 0.62, wet);   // wet sand near the waterline
  } else {
    int L = uLayer[vMat]; if (L < 0) L = 2; tri(L, N, alb, nrm);
    if (L >= 4) alb *= 0.30 / max(dot(uTexInfo[L].rgb, vec3(0.3333)), 0.02);   // photo textures: normalise brightness
  }
  oAlb = vec4(alb, 1.0); oNrm = vec4(normalize(mat3(uView)*nrm)*0.5+0.5, 1.0); })";
// post: bloom (quarter-res bright pass + separable blur) and FXAA, composited into the window
static const char* BRIGHT_FS = R"(#version 450
in vec2 vUv; out vec4 o; uniform sampler2D uSrc; uniform vec2 uPx;
void main(){ vec3 c = vec3(0.0); for (int y = -1; y <= 1; y += 2) for (int x = -1; x <= 1; x += 2) c += texture(uSrc, vUv + vec2(x, y)*uPx).rgb;
  c *= 0.25; float l = max(c.r, max(c.g, c.b)); o = vec4(c * smoothstep(0.72, 1.0, l), 1.0); })";
static const char* BLUR9_FS = R"(#version 450
in vec2 vUv; out vec4 o; uniform sampler2D uSrc; uniform vec2 uDir;
void main(){ const float w[5] = float[](0.227, 0.194, 0.121, 0.054, 0.016); vec3 c = texture(uSrc, vUv).rgb*w[0];
  for (int i = 1; i < 5; i++) c += (texture(uSrc, vUv + uDir*float(i)).rgb + texture(uSrc, vUv - uDir*float(i)).rgb)*w[i]; o = vec4(c, 1.0); })";
static const char* POST_FS = R"(#version 450
in vec2 vUv; out vec4 o; uniform sampler2D uSrc, uBloom; uniform vec2 uPx; uniform float uBloomK, uFxaa;
vec3 fxaa(vec2 uv){
  vec3 L = vec3(0.299, 0.587, 0.114);
  vec3 cM = texture(uSrc, uv).rgb; float lNW = dot(texture(uSrc, uv + vec2(-1,-1)*uPx).rgb, L), lNE = dot(texture(uSrc, uv + vec2(1,-1)*uPx).rgb, L);
  float lSW = dot(texture(uSrc, uv + vec2(-1,1)*uPx).rgb, L), lSE = dot(texture(uSrc, uv + vec2(1,1)*uPx).rgb, L), lM = dot(cM, L);
  float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE))), lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
  if (lMax - lMin < max(0.0312, lMax*0.125)) return cM;
  vec2 d = vec2(-((lNW + lNE) - (lSW + lSE)), (lNW + lSW) - (lNE + lSE));
  float red = max((lNW + lNE + lSW + lSE)*0.03125, 1.0/128.0), rcp = 1.0/(min(abs(d.x), abs(d.y)) + red);
  d = clamp(d*rcp, -8.0, 8.0)*uPx;
  vec3 A = 0.5*(texture(uSrc, uv + d*(1.0/3.0 - 0.5)).rgb + texture(uSrc, uv + d*(2.0/3.0 - 0.5)).rgb);
  vec3 B = A*0.5 + 0.25*(texture(uSrc, uv - d*0.5).rgb + texture(uSrc, uv + d*0.5).rgb);
  float lB = dot(B, L); return (lB < lMin || lB > lMax) ? A : B;
}
void main(){ vec3 c = uFxaa > 0.5 ? fxaa(vUv) : texture(uSrc, vUv).rgb;
  c += texture(uBloom, vUv).rgb*uBloomK;
  vec2 q = vUv - 0.5; c *= 1.0 - dot(q, q)*0.35;   // light vignette
  o = vec4(c, 1.0); })";
struct DrawItem { GpuMesh* gm; float model[16]; float nrm[9]; float c[3]; float r; bool tint; double org[3] = { 0, 0, 0 }; };
struct LineSet { std::vector<float> pts; float color[4]; bool points = false, depth = false; float size = 0.02f; };

struct Renderer {
  static constexpr int SHADOW_RES = 2048;
  GLuint pBright = 0, pBlur9 = 0, pPost = 0, fbB[2] = { 0, 0 }, tB[2] = { 0, 0 }; int bW = 0, bH = 0; bool post = true, fxaa = true; float bloom = 0.55f;
  GLuint pFol = 0, pFolSh = 0, pSb = 0, nrmArr = 0, fbRefr = 0, tRefr = 0; int refrW = 0, refrH = 0;
  GLuint texArr = 0, skyTex = 0; int texLayer[64]; float texInfo[32] = {}; float texOrg[3] = { 0, 0, 0 };   // material textures, sky panorama
  GLuint pShadow = 0, tShadow = 0, fbShadow = 0; M4 lvp; int shadowDraws = 0;
  GLuint pWHF = 0, pWFace = 0;
  GLuint pGlass = 0, pWMesh = 0, pFluidD = 0, pFluidB = 0, pFluidC = 0, wmVAO = 0, wmVBO = 0, glVAO = 0, glVBO = 0, fbFD = 0, fbFD2 = 0, fbFT = 0, tFD = 0, tFD2 = 0, tFT = 0, tFZ = 0;
  GLuint pGB, pInst, pSSAO, pBlur, pLight, pLine, pWater = 0, emptyVAO, lineVAO, lineBuf, waterVAO = 0, waterVBO = 0;
  GLuint fbG = 0, fbAO = 0, fbAO2 = 0, fbOut = 0, tAlb = 0, tNrm = 0, tDepth = 0, tAO = 0, tAO2 = 0, tOut = 0, tOutDepth = 0;
  int w = 0, h = 0;
  float pal[192] = {}, kernel[48], tints[48];
  bool ssao = true, contactShadows = false;
  int draws = 0; double tris = 0;
  std::string err;

  bool init() {
    pGB = compileProgram(GB_VS, GB_FS, err); pInst = compileProgram(INST_VS, GB_FS, err); pSSAO = compileProgram(FS_VS, SSAO_FS, err);
    pBlur = compileProgram(FS_VS, BLUR_FS, err); pLight = compileProgram(FS_VS, LIGHT_FS, err); pLine = compileProgram(LINE_VS, LINE_FS, err);
    pWater = compileProgram(WATER_VS, WATER_FS, err);
    pWMesh = compileProgram(WMESH_VS, WMESH_FS, err); pWHF = compileProgram(WHF_VS, WMESH_FS, err); pWFace = compileProgram(WFACE_VS, WMESH_FS, err); pGlass = compileProgram(WMESH_VS, GLASS_FS, err); pFluidD = compileProgram(FLUIDP_VS, FLUIDD_FS, err);
    pFluidB = compileProgram(FS_VS, FLUIDB_FS, err); pFluidC = compileProgram(FS_VS, FLUIDC_FS, err);
    glGenVertexArrays(1, &wmVAO); glGenBuffers(1, &wmVBO); glBindVertexArray(wmVAO); glBindBuffer(GL_ARRAY_BUFFER, wmVBO);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, nullptr); glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (void*)12); glBindVertexArray(0);
    glGenVertexArrays(1, &glVAO); glGenBuffers(1, &glVBO); glBindVertexArray(glVAO); glBindBuffer(GL_ARRAY_BUFFER, glVBO);   // glass panes: own buffer, the water one is cached
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, nullptr); glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (void*)12); glBindVertexArray(0);
    pShadow = compileProgram(SH_VS, SH_FS, err); pFol = compileProgram(FOL_VS, FOL_FS, err); pFolSh = compileProgram(FOLSH_VS, FOLSH_FS, err); pSb = compileProgram(SB_VS, SB_FS, err); pBright = compileProgram(FS_VS, BRIGHT_FS, err); pBlur9 = compileProgram(FS_VS, BLUR9_FS, err); pPost = compileProgram(FS_VS, POST_FS, err);
    tShadow = tex(SHADOW_RES, SHADOW_RES, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
    glGenFramebuffers(1, &fbShadow); glBindFramebuffer(GL_FRAMEBUFFER, fbShadow);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tShadow, 0);
    { GLenum none = GL_NONE; glDrawBuffers(1, &none); } glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glGenVertexArrays(1, &emptyVAO); glGenVertexArrays(1, &lineVAO); glGenBuffers(1, &lineBuf);
    glBindVertexArray(lineVAO); glBindBuffer(GL_ARRAY_BUFFER, lineBuf); glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, nullptr); glBindVertexArray(0);
    // water quad: 120 m across, recentred on the camera each frame
    glGenVertexArrays(1, &waterVAO); glGenBuffers(1, &waterVBO);
    glBindVertexArray(waterVAO); glBindBuffer(GL_ARRAY_BUFFER, waterVBO);
    const float Q = 60.f;
    float quad[18] = { -Q, 0, -Q, Q, 0, -Q, Q, 0, Q, -Q, 0, -Q, Q, 0, Q, -Q, 0, Q };
    glBufferData(GL_ARRAY_BUFFER, sizeof quad, quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, nullptr); glBindVertexArray(0);
    syncPalette();
    unsigned seed = 1; auto rnd = [&] { seed = (unsigned)((seed * 16807ull) % 2147483647ull); return seed / 2147483647.0; };
    for (int i = 0; i < 16; i++) {
      double x = rnd() * 2 - 1, y = rnd() * 2 - 1, z = rnd() * 0.9 + 0.1, l = std::sqrt(x * x + y * y + z * z); double s = i / 16.0; s = 0.15 + 0.85 * s * s; double r = (0.3 + 0.7 * rnd()) * s;
      kernel[i * 3] = float(x / l * r); kernel[i * 3 + 1] = float(y / l * r); kernel[i * 3 + 2] = float(z / l * r);
    }
    for (int i = 0; i < 16; i++) { double hh = i / 16.0 * 6.2832; tints[i * 3] = float(0.55 + 0.45 * std::cos(hh)); tints[i * 3 + 1] = float(0.55 + 0.45 * std::cos(hh - 2.094)); tints[i * 3 + 2] = float(0.55 + 0.45 * std::cos(hh + 2.094)); }
    return err.empty();
  }
  void syncPalette() { auto& M = MATS(); for (size_t i = 0; i < M.size() && i < 64; i++) memcpy(pal + i * 3, M[i].c, 12); }
  GLuint tex(int W, int H, GLenum internal, GLenum fmt, GLenum type, GLenum filter) {
    GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, internal, W, H, 0, fmt, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); return t;
  }
  void resize(int W, int H) {
    if (W == w && H == h) return; w = W; h = H;
    GLuint ts[] = { tAlb, tNrm, tDepth, tAO, tAO2, tOut, tOutDepth, tFD, tFD2, tFT, tFZ }; for (GLuint t : ts) if (t) glDeleteTextures(1, &t);
    GLuint fs[] = { fbG, fbAO, fbAO2, fbOut, fbFD, fbFD2, fbFT }; for (GLuint f : fs) if (f) glDeleteFramebuffers(1, &f);
    tAlb = tex(W, H, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST); tNrm = tex(W, H, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST);
    tDepth = tex(W, H, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
    tAO = tex(W, H, GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR); tAO2 = tex(W, H, GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR);
    tOut = tex(W, H, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR); tOutDepth = tex(W, H, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
    glGenFramebuffers(1, &fbG); glBindFramebuffer(GL_FRAMEBUFFER, fbG);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tAlb, 0); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, tNrm, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tDepth, 0);
    GLenum db[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 }; glDrawBuffers(2, db);
    glGenFramebuffers(1, &fbAO); glBindFramebuffer(GL_FRAMEBUFFER, fbAO); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tAO, 0);
    glGenFramebuffers(1, &fbAO2); glBindFramebuffer(GL_FRAMEBUFFER, fbAO2); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tAO2, 0);
    glGenFramebuffers(1, &fbOut); glBindFramebuffer(GL_FRAMEBUFFER, fbOut); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tOut, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tOutDepth, 0);
    // screen-space fluid: linear depth (+ its blurred copy) and additive thickness
    tFD = tex(W, H, 0x822E, GL_RED, GL_FLOAT, GL_NEAREST); tFD2 = tex(W, H, 0x822E, GL_RED, GL_FLOAT, GL_NEAREST); tFT = tex(W, H, 0x822D, GL_RED, GL_FLOAT, GL_LINEAR);
    tFZ = tex(W, H, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
    glGenFramebuffers(1, &fbFD); glBindFramebuffer(GL_FRAMEBUFFER, fbFD); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tFD, 0); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tFZ, 0);
    glGenFramebuffers(1, &fbFD2); glBindFramebuffer(GL_FRAMEBUFFER, fbFD2); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tFD2, 0);
    glGenFramebuffers(1, &fbFT); glBindFramebuffer(GL_FRAMEBUFFER, fbFT); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tFT, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  }
  GpuMesh* upload(const MeshData& m) {
    auto* g = new GpuMesh(); glGenVertexArrays(1, &g->vao); glBindVertexArray(g->vao);
    glGenBuffers(1, &g->vbo); glBindBuffer(GL_ARRAY_BUFFER, g->vbo); glBufferData(GL_ARRAY_BUFFER, m.v.size(), m.v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 4, GL_UNSIGNED_SHORT, GL_FALSE, 12, nullptr);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_INT_2_10_10_10_REV, GL_TRUE, 12, (void*)8);
    glGenBuffers(1, &g->ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g->ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, m.idx.size() * 2, m.idx.data(), GL_STATIC_DRAW);
    glBindVertexArray(0); g->count = (int)m.idx.size(); g->nv = m.nv; return g;
  }
  // verts: 9 floats each (pos3, nrm3, u, v, palette id); mask: w*h bytes (0 = cut out), or empty for solid
  void addFoliagePart(FoliageMesh& M, const std::vector<float>& verts, int mw, int mh, const std::vector<uint8_t>& mask) {
    FoliagePart P; P.count = (int)(verts.size() / 9); if (!P.count) return;
    glGenVertexArrays(1, &P.vao); glBindVertexArray(P.vao); glGenBuffers(1, &P.vbo); glBindBuffer(GL_ARRAY_BUFFER, P.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * 4, verts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 36, nullptr);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 36, (void*)12);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 36, (void*)24);
    glBindVertexArray(0);
    if (mw && !mask.empty()) {
      std::vector<uint8_t> m8(mask.size()); for (size_t i = 0; i < mask.size(); i++) m8[i] = mask[i] ? 255 : 0;
      glGenTextures(1, &P.tex); glBindTexture(GL_TEXTURE_2D, P.tex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, mw, mh, 0, GL_RED, GL_UNSIGNED_BYTE, m8.data()); glGenerateMipmap(GL_TEXTURE_2D);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT); P.masked = true;
    }
    M.parts.push_back(P);
  }
  template <class Fn> void drawFoliage(const std::vector<FoliageDraw>& list, const float (*planes)[4], GLuint prog, Fn perItem) {
    glDisable(GL_CULL_FACE); glUseProgram(prog); glActiveTexture(GL_TEXTURE0); glUniform1i(glGetUniformLocation(prog, "uMask"), 0);
    GLint uMk = glGetUniformLocation(prog, "uMasked");
    for (auto& d : list) {
      if (!visible(planes, d.c, d.r)) continue; perItem(d);
      for (auto& p : d.m->parts) { glUniform1f(uMk, p.masked ? 1.f : 0.f); glBindTexture(GL_TEXTURE_2D, p.tex); glBindVertexArray(p.vao); glDrawArrays(GL_TRIANGLES, 0, p.count); draws++; tris += p.count / 3.0; }
    }
    glBindVertexArray(0);
  }
  // material textures: RGBA 512x512 layers; each palette id may point at one layer
  void setMaterialTextures(const std::vector<std::vector<uint8_t>>& layers, const std::vector<float>& tileM, const std::vector<std::vector<uint8_t>>* normals = nullptr) {
    for (int i = 0; i < 64; i++) texLayer[i] = -1;
    if (texArr) glDeleteTextures(1, &texArr); texArr = 0; if (layers.empty()) return;
    glGenTextures(1, &texArr); glBindTexture(GL_TEXTURE_2D_ARRAY, texArr);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_SRGB8_ALPHA8, 512, 512, (GLsizei)layers.size(), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    for (size_t l = 0; l < layers.size(); l++) {
      glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, (GLint)l, 512, 512, 1, GL_RGBA, GL_UNSIGNED_BYTE, layers[l].data());
      double m[3] = { 0, 0, 0 }; for (size_t i = 0; i < layers[l].size(); i += 4) for (int k = 0; k < 3; k++) { double c = layers[l][i + k] / 255.0; m[k] += std::pow(c, 2.2); }
      for (int k = 0; k < 3; k++) texInfo[l * 4 + k] = float(m[k] / (512 * 512)); texInfo[l * 4 + 3] = tileM[l];
    }
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
    glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, 8.0f);   // anisotropic filtering
    if (nrmArr) glDeleteTextures(1, &nrmArr); nrmArr = 0;
    if (normals && normals->size() == layers.size()) {
      glGenTextures(1, &nrmArr); glBindTexture(GL_TEXTURE_2D_ARRAY, nrmArr);
      glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, 512, 512, (GLsizei)layers.size(), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
      for (size_t l = 0; l < normals->size(); l++) glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, (GLint)l, 512, 512, 1, GL_RGBA, GL_UNSIGNED_BYTE, (*normals)[l].data());
      glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
      glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
      glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, 8.0f);
    }
  }
  void setSky(int w, int h, const uint8_t* rgba) {
    if (skyTex) glDeleteTextures(1, &skyTex); skyTex = 0; if (!rgba) return;
    glGenTextures(1, &skyTex); glBindTexture(GL_TEXTURE_2D, skyTex); glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba); glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }
  void destroy(GpuMesh* g) { if (!g) return; glDeleteVertexArrays(1, &g->vao); glDeleteBuffers(1, &g->vbo); glDeleteBuffers(1, &g->ibo); delete g; }

  struct Frame {
    M4 view, proj, vp, invProj; float invViewRot[9]; float planes[6][4];
    std::vector<DrawItem>* statics; std::vector<DrawItem>* dyn;
    struct Inst { GpuMesh* gm; float com[3]; GLuint cmdBuf; int type; unsigned listBase; }; std::vector<Inst> inst;
    float lights[3][6]; std::vector<LineSet> lines;
    float sun[3] = { 0, 1, 0 }, sunCol[3] = { 1, 1, 1 }, skyZen[3] = { 0.05f, 0.14f, 0.40f }, skyHor[3] = { 0.42f, 0.52f, 0.66f }, fogK = 0.0f;
    bool water = false; float waterY = 0.0f, waterTime = 0.0f, camPos[3] = { 0, 0, 0 };
    std::function<void()> gExtra;
    std::function<void(GLuint fb, GLuint depthTex, int w, int h)> postScene;   // after lighting + water, before overlays (clouds)                         // extra G-buffer geometry (grass), drawn after the foliage
    float origin[3] = { 0, 0, 0 }; float thickScale = 1.0f; float voxM = 0.01f;
    float shadowR = 0.0f; double camWorld[3] = { 0, 0, 0 };   // half-size of the sun shadow map around the camera (m); 0 = off
    float waterDeep[3] = { 0.010f, 0.065f, 0.090f }, waterShallow[3] = { 0.05f, 0.26f, 0.26f };
    const std::vector<float>* glass = nullptr; float scenery = 0;   // window panes (pos3 + normal3 per vertex), painted outside view
    // voxel water, all in GPU buffers (voxelwater.h): cells, solid bits, surface per column, faces of falling water + draw command
    struct VoxWater { GLuint cells = 0, solid = 0, surf = 0, faces = 0, cmd = 0; int n[3] = { 0, 0, 0 }; float org[3] = { 0, 0, 0 }, cell = 0.02f; } vw;
    const std::vector<FoliageDraw>* foliage = nullptr; const std::vector<FoliageDraw>* meshes = nullptr; float eyeY = 0;   // textured static meshes
    bool simOn = false; float simRect[4] = { 0, 0, 0, 0 };   // simulated sea window (camera-relative); seaDraw draws it
    std::function<void(GLuint depthTex, GLuint refrTex, GLuint skyTex, int w, int h)> seaDraw;
    bool refraction = false, pool = false; float poolY = 0, poolRect[4] = { 0, 0, 0, 0 };   // water extras (camera-relative pool)
    bool textures = false, skybox = false; float texOrg[3] = { 0, 0, 0 };   // material textures on; sky panorama on; world offset for texture coordinates    // alpha-tested model trees and plants
    GLuint fluidBuf = 0; int fluidN = 0; float fluidR = 0.012f;   // GPU fluid particles (vec4 world positions)
    float refl[3] = { 0.42f, 0.40f, 0.37f }; float wDeep[3] = { 0.02f, 0.10f, 0.13f }, wShallow[3] = { 0.30f, 0.55f, 0.60f };
  };
  static bool visible(const float (*P)[4], const float* c, float r) { for (int i = 0; i < 6; i++) if (P[i][0] * c[0] + P[i][1] * c[1] + P[i][2] * c[2] + P[i][3] < -r) return false; return true; }
  static void planesFrom(const M4& m, float (*P)[4]) {
    const float* a = m.m; float r[4][4]; for (int i = 0; i < 4; i++) for (int k = 0; k < 4; k++) r[i][k] = a[k * 4 + i];
    int idx = 0; for (int row = 0; row < 3; row++) for (int s = 1; s >= -1; s -= 2) {
      float p[4]; for (int k = 0; k < 4; k++) p[k] = r[3][k] + s * r[row][k]; float l = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
      for (int k = 0; k < 4; k++) P[idx][k] = p[k] / l; idx++;
    }
  }
  // renders into an offscreen target, then blits into the window viewport (x, y, vw, vh)
  // sun shadow map: orthographic, centred on the camera (camera-relative space), snapped to whole texels
  void renderShadow(const Frame& f, const double* camWorld) {
    double R = f.shadowR; V3 sun = v3(f.sun[0], f.sun[1], f.sun[2]);
    Basis b; b.f = sun * -1.0; V3 up = std::fabs(b.f.y) > 0.95 ? v3(1, 0, 0) : v3(0, 1, 0);
    b.r = cross(b.f, up); b.r = b.r * (1 / len(b.r)); b.u = cross(b.r, b.f);
    M4 view = viewMatrix(v3(0, 0, 0), b);
    double texel = 2 * R / SHADOW_RES, E[3] = { camWorld[0], camWorld[1], camWorld[2] };
    double er = E[0] * b.r.x + E[1] * b.r.y + E[2] * b.r.z, eu = E[0] * b.u.x + E[1] * b.u.y + E[2] * b.u.z;
    view.m[12] += float(std::fmod(er, texel)); view.m[13] += float(std::fmod(eu, texel));
    M4 ortho; float o[16] = { float(1 / R), 0, 0, 0, 0, float(1 / R), 0, 0, 0, 0, float(-1 / (3 * R)), 0, 0, 0, 0, 1 }; memcpy(ortho.m, o, sizeof o);
    lvp = mul4(ortho, view);
    float P[6][4]; planesFrom(lvp, P);
    glBindFramebuffer(GL_FRAMEBUFFER, fbShadow); glViewport(0, 0, SHADOW_RES, SHADOW_RES);
    glClearDepth(1); glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glDisable(GL_CULL_FACE);
    glUseProgram(pShadow); glUniformMatrix4fv(glGetUniformLocation(pShadow, "uLVP"), 1, GL_FALSE, lvp.m);
    GLint uM = glGetUniformLocation(pShadow, "uModel"); shadowDraws = 0;
    for (auto* list : { f.statics, f.dyn }) for (auto& d : *list) {
      if (!visible(P, d.c, d.r)) continue;
      glUniformMatrix4fv(uM, 1, GL_FALSE, d.model); glBindVertexArray(d.gm->vao); glDrawElements(GL_TRIANGLES, d.gm->count, GL_UNSIGNED_SHORT, nullptr); shadowDraws++;
    }
    if (f.meshes && !f.meshes->empty()) {
      glUseProgram(pFolSh); glUniformMatrix4fv(glGetUniformLocation(pFolSh, "uLVP"), 1, GL_FALSE, lvp.m); GLint uSM = glGetUniformLocation(pFolSh, "uModel");
      drawFoliage(*f.meshes, P, pFolSh, [&](const FoliageDraw& d) { glUniformMatrix4fv(uSM, 1, GL_FALSE, d.model); });
    }
    if (f.foliage && !f.foliage->empty()) {
      glUseProgram(pFolSh); glUniformMatrix4fv(glGetUniformLocation(pFolSh, "uLVP"), 1, GL_FALSE, lvp.m); GLint uFM = glGetUniformLocation(pFolSh, "uModel");
      drawFoliage(*f.foliage, P, pFolSh, [&](const FoliageDraw& d) { glUniformMatrix4fv(uFM, 1, GL_FALSE, d.model); });
    }
    glBindVertexArray(0);
  }
  void render(const Frame& f, int vx, int vy) {
    gpuprof::mark(gpuprof::P_BEGIN);
    draws = 0; tris = 0;
    if (f.shadowR > 0) renderShadow(f, f.camWorld);
    glBindFramebuffer(GL_FRAMEBUFFER, fbG); glViewport(0, 0, w, h);
    glClearColor(0, 0, 0, 0); glClearDepth(1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glDisable(GL_BLEND);
    glUseProgram(pGB);
    glUniformMatrix4fv(glGetUniformLocation(pGB, "uView"), 1, GL_FALSE, f.view.m); glUniformMatrix4fv(glGetUniformLocation(pGB, "uProj"), 1, GL_FALSE, f.proj.m);
    glUniform3fv(glGetUniformLocation(pGB, "uPal"), 64, pal);
    { int lay[64]; for (int i = 0; i < 64; i++) lay[i] = texArr && f.textures ? texLayer[i] : -1; glUniform1iv(glGetUniformLocation(pGB, "uLayer"), 64, lay);
      glUniform4fv(glGetUniformLocation(pGB, "uTexInfo"), 8, texInfo); glUniform3fv(glGetUniformLocation(pGB, "uTexOrg"), 1, f.texOrg);
      glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D_ARRAY, texArr); glUniform1i(glGetUniformLocation(pGB, "uTex"), 3); glActiveTexture(GL_TEXTURE0); }
    GLint uModel = glGetUniformLocation(pGB, "uModel"), uN = glGetUniformLocation(pGB, "uNrmM"), uT = glGetUniformLocation(pGB, "uTint");
    for (auto* list : { f.statics, f.dyn }) for (auto& d : *list) {
      if (!visible(f.planes, d.c, d.r)) continue;
      glUniformMatrix4fv(uModel, 1, GL_FALSE, d.model); glUniformMatrix3fv(uN, 1, GL_FALSE, d.nrm);
      float t[3] = { 1, 1, 1 }; if (d.tint) { t[0] = t[1] = 1.18f; t[2] = 1.0f; } glUniform3fv(uT, 1, t);
      glBindVertexArray(d.gm->vao); glDrawElements(GL_TRIANGLES, d.gm->count, GL_UNSIGNED_SHORT, nullptr); draws++; tris += d.gm->count / 3.0;
    }
    if (f.meshes && !f.meshes->empty() && texArr && nrmArr) {
      glUseProgram(pSb);
      glUniformMatrix4fv(glGetUniformLocation(pSb, "uView"), 1, GL_FALSE, f.view.m); glUniformMatrix4fv(glGetUniformLocation(pSb, "uProj"), 1, GL_FALSE, f.proj.m);
      int lay[64]; for (int i = 0; i < 64; i++) lay[i] = texLayer[i]; glUniform1iv(glGetUniformLocation(pSb, "uLayer"), 64, lay);
      glUniform4fv(glGetUniformLocation(pSb, "uTexInfo"), 8, texInfo); glUniform3fv(glGetUniformLocation(pSb, "uTexOrg"), 1, f.texOrg);
      glUniform1f(glGetUniformLocation(pSb, "uEyeY"), f.eyeY); glUniform1f(glGetUniformLocation(pSb, "uWaterY"), f.waterY + f.eyeY);
      glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D_ARRAY, texArr); glUniform1i(glGetUniformLocation(pSb, "uTex"), 3);
      glActiveTexture(GL_TEXTURE0 + 5); glBindTexture(GL_TEXTURE_2D_ARRAY, nrmArr); glUniform1i(glGetUniformLocation(pSb, "uNrmTex"), 5); glActiveTexture(GL_TEXTURE0);
      GLint sM = glGetUniformLocation(pSb, "uModel"), sN = glGetUniformLocation(pSb, "uNrmM");
      glEnable(GL_CULL_FACE);
      for (auto& d : *f.meshes) {
        if (!visible(f.planes, d.c, d.r)) continue; glUniformMatrix4fv(sM, 1, GL_FALSE, d.model); glUniformMatrix3fv(sN, 1, GL_FALSE, d.nrm);
        for (auto& p : d.m->parts) { glBindVertexArray(p.vao); glDrawArrays(GL_TRIANGLES, 0, p.count); draws++; tris += p.count / 3.0; }
      }
      glBindVertexArray(0);
    }
    if (f.foliage && !f.foliage->empty()) {
      glUseProgram(pFol);
      glUniformMatrix4fv(glGetUniformLocation(pFol, "uView"), 1, GL_FALSE, f.view.m); glUniformMatrix4fv(glGetUniformLocation(pFol, "uProj"), 1, GL_FALSE, f.proj.m);
      glUniform3fv(glGetUniformLocation(pFol, "uPal"), 64, pal);
      GLint fM = glGetUniformLocation(pFol, "uModel"), fN = glGetUniformLocation(pFol, "uNrmM");
      drawFoliage(*f.foliage, f.planes, pFol, [&](const FoliageDraw& d) { glUniformMatrix4fv(fM, 1, GL_FALSE, d.model); glUniformMatrix3fv(fN, 1, GL_FALSE, d.nrm); });
      glEnable(GL_CULL_FACE);
    }
    gpuprof::mark(gpuprof::P_GBUF);
    if (f.gExtra) { f.gExtra(); glBindVertexArray(0); }
    if (!f.inst.empty()) {
      glUseProgram(pInst);
      glUniformMatrix4fv(glGetUniformLocation(pInst, "uView"), 1, GL_FALSE, f.view.m); glUniformMatrix4fv(glGetUniformLocation(pInst, "uProj"), 1, GL_FALSE, f.proj.m);
      glUniform3fv(glGetUniformLocation(pInst, "uPal"), 64, pal); glUniform3fv(glGetUniformLocation(pInst, "uTints"), 16, tints);
      float one[3] = { 1, 1, 1 }; glUniform3fv(glGetUniformLocation(pInst, "uTint"), 1, one);
      for (auto& it : f.inst) {
        glUniform3fv(glGetUniformLocation(pInst, "uCom"), 1, it.com); glUniform1ui(glGetUniformLocation(pInst, "uListBase"), it.listBase);
        glUniform3fv(glGetUniformLocation(pInst, "uOrigin"), 1, f.origin); { float vm[3] = { 0.01f, 0, 0 }; glUniform3fv(glGetUniformLocation(pInst, "uVoxM"), 1, vm); }   // prop meshes are always 1 cm voxels
        glBindVertexArray(it.gm->vao); glBindBuffer(GL_DRAW_INDIRECT_BUFFER, it.cmdBuf);
        glDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_SHORT, (void*)(size_t)(it.type * 20)); draws++;
      }
      glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
    }
    glDisable(GL_CULL_FACE); glDisable(GL_DEPTH_TEST); glBindVertexArray(emptyVAO);
    auto bindTex = [](int unit, GLuint t, GLint l) { glActiveTexture(GL_TEXTURE0 + unit); glBindTexture(GL_TEXTURE_2D, t); glUniform1i(l, unit); };
    if (ssao) {
      glBindFramebuffer(GL_FRAMEBUFFER, fbAO); glUseProgram(pSSAO);
      bindTex(0, tDepth, glGetUniformLocation(pSSAO, "uDepth")); bindTex(1, tNrm, glGetUniformLocation(pSSAO, "uNrm"));
      glUniformMatrix4fv(glGetUniformLocation(pSSAO, "uInvProj"), 1, GL_FALSE, f.invProj.m); glUniformMatrix4fv(glGetUniformLocation(pSSAO, "uProj"), 1, GL_FALSE, f.proj.m);
      glUniform3fv(glGetUniformLocation(pSSAO, "uKernel"), 16, kernel); glUniform1f(glGetUniformLocation(pSSAO, "uRadius"), 0.22f);
      glDrawArrays(GL_TRIANGLES, 0, 3);
      glBindFramebuffer(GL_FRAMEBUFFER, fbAO2); glUseProgram(pBlur); bindTex(0, tAO, glGetUniformLocation(pBlur, "uAO")); glUniform2f(glGetUniformLocation(pBlur, "uTexel"), 1.f / w, 1.f / h);
      glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fbOut); glViewport(0, 0, w, h);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_ALWAYS); glDepthMask(GL_TRUE);
    glUseProgram(pLight);
    bindTex(0, tDepth, glGetUniformLocation(pLight, "uDepth")); bindTex(1, tNrm, glGetUniformLocation(pLight, "uNrm")); bindTex(2, tAlb, glGetUniformLocation(pLight, "uAlb")); bindTex(3, tAO2, glGetUniformLocation(pLight, "uAO"));
    glUniformMatrix4fv(glGetUniformLocation(pLight, "uInvProj"), 1, GL_FALSE, f.invProj.m); glUniformMatrix4fv(glGetUniformLocation(pLight, "uProj"), 1, GL_FALSE, f.proj.m);
    glUniformMatrix3fv(glGetUniformLocation(pLight, "uInvViewRot"), 1, GL_FALSE, f.invViewRot);
    float lp[9], lc[9]; const float* v = f.view.m;
    for (int i = 0; i < 3; i++) { const float* L = f.lights[i]; lp[i * 3] = v[0] * L[0] + v[4] * L[1] + v[8] * L[2] + v[12]; lp[i * 3 + 1] = v[1] * L[0] + v[5] * L[1] + v[9] * L[2] + v[13]; lp[i * 3 + 2] = v[2] * L[0] + v[6] * L[1] + v[10] * L[2] + v[14]; memcpy(lc + i * 3, L + 3, 12); }
    glUniform3fv(glGetUniformLocation(pLight, "uLPos"), 3, lp); glUniform3fv(glGetUniformLocation(pLight, "uLCol"), 3, lc);
    glUniform3fv(glGetUniformLocation(pLight, "uSunDir"), 1, f.sun); glUniform3fv(glGetUniformLocation(pLight, "uSunCol"), 1, f.sunCol);
    glUniform1f(glGetUniformLocation(pLight, "uScenery"), f.scenery);
    glUniform1f(glGetUniformLocation(pLight, "uSkyBox"), f.skybox && skyTex ? 1.f : 0.f); bindTex(7, skyTex, glGetUniformLocation(pLight, "uSkyTex"));
    glUniform3fv(glGetUniformLocation(pLight, "uSkyZen"), 1, f.skyZen); glUniform3fv(glGetUniformLocation(pLight, "uSkyHor"), 1, f.skyHor);
    glUniform1f(glGetUniformLocation(pLight, "uFogK"), f.fogK);
    bindTex(4, tShadow, glGetUniformLocation(pLight, "uShadow")); glUniformMatrix4fv(glGetUniformLocation(pLight, "uLVP"), 1, GL_FALSE, lvp.m);
    glUniform1f(glGetUniformLocation(pLight, "uShadowOn"), f.shadowR > 0 ? 1.f : 0.f); glUniform1f(glGetUniformLocation(pLight, "uShadowTexel"), 1.f / SHADOW_RES);
    glUniform1f(glGetUniformLocation(pLight, "uShadowNormal"), float(f.shadowR * 2.0 / SHADOW_RES * 1.5));
    glUniform1f(glGetUniformLocation(pLight, "uAOOn"), ssao ? 1.f : 0.f); glUniform1f(glGetUniformLocation(pLight, "uCSOn"), contactShadows ? 1.f : 0.f);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    // water: translucent plane depth-tested against the scene depth just written
    if (f.water) {
      if (f.refraction) {   // copy the lit scene for the refraction lookup
        if (refrW != w || refrH != h) {
          if (tRefr) glDeleteTextures(1, &tRefr); if (fbRefr) glDeleteFramebuffers(1, &fbRefr);
          glGenTextures(1, &tRefr); glBindTexture(GL_TEXTURE_2D, tRefr); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
          glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
          glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
          glGenFramebuffers(1, &fbRefr); glBindFramebuffer(GL_FRAMEBUFFER, fbRefr); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tRefr, 0); refrW = w; refrH = h;
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fbOut); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbRefr); glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, fbOut); glViewport(0, 0, w, h);
      }
      glUseProgram(pWater);
      bindTex(6, tRefr, glGetUniformLocation(pWater, "uRefr")); bindTex(7, skyTex, glGetUniformLocation(pWater, "uSkyTex"));
      glUniform1f(glGetUniformLocation(pWater, "uRefrOn"), f.refraction && tRefr ? 1.f : 0.f); glUniform1f(glGetUniformLocation(pWater, "uSkyBox"), f.skybox && skyTex ? 1.f : 0.f);
      glUniform1f(glGetUniformLocation(pWater, "uSimOn"), f.simOn ? 1.f : 0.f); glUniform4fv(glGetUniformLocation(pWater, "uSimRect"), 1, f.simRect);
      glUniform1f(glGetUniformLocation(pWater, "uPoolOn"), f.pool ? 1.f : 0.f); glUniform1f(glGetUniformLocation(pWater, "uPoolY"), f.poolY); glUniform4fv(glGetUniformLocation(pWater, "uPoolRect"), 1, f.poolRect);
      glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE);
      glUniformMatrix4fv(glGetUniformLocation(pWater, "uView"), 1, GL_FALSE, f.view.m); glUniformMatrix4fv(glGetUniformLocation(pWater, "uProj"), 1, GL_FALSE, f.proj.m);
      glUniformMatrix4fv(glGetUniformLocation(pWater, "uInvProj"), 1, GL_FALSE, f.invProj.m);
      glUniformMatrix3fv(glGetUniformLocation(pWater, "uInvViewRot"), 1, GL_FALSE, f.invViewRot);
      bindTex(0, tDepth, glGetUniformLocation(pWater, "uDepth"));
      glUniform1f(glGetUniformLocation(pWater, "uWaterY"), f.waterY); glUniform1f(glGetUniformLocation(pWater, "uTime"), f.waterTime);
      glUniform3fv(glGetUniformLocation(pWater, "uOrigin"), 1, f.origin); glUniform1f(glGetUniformLocation(pWater, "uThickScale"), f.thickScale);
      glUniform3fv(glGetUniformLocation(pWater, "uCamPos"), 1, f.camPos);
      glUniform3fv(glGetUniformLocation(pWater, "uSunDir"), 1, f.sun); glUniform3fv(glGetUniformLocation(pWater, "uSunCol"), 1, f.sunCol);
      glUniform3fv(glGetUniformLocation(pWater, "uSkyHor"), 1, f.skyHor);
      glUniform3fv(glGetUniformLocation(pWater, "uDeep"), 1, f.waterDeep); glUniform3fv(glGetUniformLocation(pWater, "uShallow"), 1, f.waterShallow);
      glUniform1f(glGetUniformLocation(pWater, "uFogK"), f.fogK);
      glBindVertexArray(emptyVAO); if (!f.simOn || f.pool) { glDrawArrays(GL_TRIANGLES, 0, 3); draws++; }   // the simulated sea draws itself out to the horizon
      glDisable(GL_BLEND); glDepthMask(GL_TRUE); glBindVertexArray(emptyVAO);
      if (f.seaDraw) { f.seaDraw(tDepth, f.refraction ? tRefr : 0, f.skybox ? skyTex : 0, w, h); draws++; glBindFramebuffer(GL_FRAMEBUFFER, fbOut); glViewport(0, 0, w, h); glBindVertexArray(emptyVAO); glUseProgram(0); }
    }
    // voxel water surface + screen-space GPU fluid (room light highlight, ceiling reflection)
    if (f.vw.surf || f.fluidN > 0) {
      const float* L = f.lights[0]; const float* v = f.view.m;
      float lpv[3] = { v[0] * L[0] + v[4] * L[1] + v[8] * L[2] + v[12], v[1] * L[0] + v[5] * L[1] + v[9] * L[2] + v[13], v[2] * L[0] + v[6] * L[1] + v[10] * L[2] + v[14] };
      auto shadeU = [&](GLuint p) {
        glUniform3fv(glGetUniformLocation(p, "uLPosV"), 1, lpv); glUniform3fv(glGetUniformLocation(p, "uLColW"), 1, L + 3);
        glUniform3fv(glGetUniformLocation(p, "uRefl"), 1, f.refl); glUniform3fv(glGetUniformLocation(p, "uDeep"), 1, f.wDeep); glUniform3fv(glGetUniformLocation(p, "uShallow"), 1, f.wShallow);
        glUniform1f(glGetUniformLocation(p, "uWTime"), f.waterTime); glUniformMatrix4fv(glGetUniformLocation(p, "uInvProj"), 1, GL_FALSE, f.invProj.m);
      };
      if (f.vw.surf) {   // resting water: one quad per column; falling water: its exposed faces
        const auto& W = f.vw; glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, W.cells); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, W.solid); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 7, W.surf); glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 9, W.faces);
        glBindFramebuffer(GL_FRAMEBUFFER, fbOut); glBindVertexArray(emptyVAO);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDisable(GL_CULL_FACE);
        for (GLuint p : { pWHF, pWFace }) {
          glUseProgram(p); shadeU(p);
          glUniformMatrix4fv(glGetUniformLocation(p, "uView"), 1, GL_FALSE, f.view.m); glUniformMatrix4fv(glGetUniformLocation(p, "uProj"), 1, GL_FALSE, f.proj.m);
          glUniform3fv(glGetUniformLocation(p, "uOrigin"), 1, f.origin); glUniform2f(glGetUniformLocation(p, "uSize"), (float)w, (float)h);
          glUniform3fv(glGetUniformLocation(p, "uHFO"), 1, W.org); glUniform1f(glGetUniformLocation(p, "uCell"), W.cell); bindTex(0, tDepth, glGetUniformLocation(p, "uDepth"));
          if (p == pWHF) { glUniform2f(glGetUniformLocation(p, "uNf"), (float)W.n[0], (float)W.n[2]); glDrawArraysInstanced(GL_TRIANGLES, 0, 6, W.n[0] * W.n[2]); }
          else { int g[4] = { W.n[0], W.n[1], W.n[2], 1 << 20 }; glUniform4iv(glGetUniformLocation(p, "uG"), 1, g); glBindBuffer(GL_DRAW_INDIRECT_BUFFER, W.cmd); glDrawArraysIndirect(GL_TRIANGLES, nullptr); glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0); }
          draws++;
        }
        glDisable(GL_BLEND); glDepthMask(GL_TRUE);
      }
      if (f.fluidN > 0) {
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 20, f.fluidBuf); glEnable(GL_PROGRAM_POINT_SIZE); glBindVertexArray(emptyVAO);
        glUseProgram(pFluidD);
        glUniformMatrix4fv(glGetUniformLocation(pFluidD, "uView"), 1, GL_FALSE, f.view.m); glUniformMatrix4fv(glGetUniformLocation(pFluidD, "uProj"), 1, GL_FALSE, f.proj.m);
        glUniform3fv(glGetUniformLocation(pFluidD, "uOrigin"), 1, f.origin); glUniform1f(glGetUniformLocation(pFluidD, "uR"), f.fluidR); glUniform1f(glGetUniformLocation(pFluidD, "uViewH"), (float)h);
        // depth of the nearest sphere
        glBindFramebuffer(GL_FRAMEBUFFER, fbFD); glClearColor(1e4f, 0, 0, 0); glClearDepth(1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
        glUniform1f(glGetUniformLocation(pFluidD, "uThick"), 0.f); glDrawArrays(GL_POINTS, 0, f.fluidN);
        // thickness: additive, no depth
        glBindFramebuffer(GL_FRAMEBUFFER, fbFT); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT); glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glUniform1f(glGetUniformLocation(pFluidD, "uThick"), 1.f); glDrawArrays(GL_POINTS, 0, f.fluidN); glDisable(GL_BLEND);
        // bilateral blur (separable, two rounds)
        glUseProgram(pFluidB); glUniform1f(glGetUniformLocation(pFluidB, "uFall"), 1.0f / (0.03f * 0.03f));
        for (int r = 0; r < 2; r++) {
          glBindFramebuffer(GL_FRAMEBUFFER, fbFD2); bindTex(0, tFD, glGetUniformLocation(pFluidB, "uD")); glUniform2f(glGetUniformLocation(pFluidB, "uDir"), 1.f / w, 0); glDrawArrays(GL_TRIANGLES, 0, 3);
          glBindFramebuffer(GL_FRAMEBUFFER, fbFD); bindTex(0, tFD2, glGetUniformLocation(pFluidB, "uD")); glUniform2f(glGetUniformLocation(pFluidB, "uDir"), 0, 1.f / h); glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        // composite into the lit image, depth-tested against the scene
        glBindFramebuffer(GL_FRAMEBUFFER, fbOut); glUseProgram(pFluidC); shadeU(pFluidC);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        bindTex(0, tDepth, glGetUniformLocation(pFluidC, "uDepth")); bindTex(1, tFD, glGetUniformLocation(pFluidC, "uFD")); bindTex(2, tFT, glGetUniformLocation(pFluidC, "uFT"));
        glUniformMatrix4fv(glGetUniformLocation(pFluidC, "uProj"), 1, GL_FALSE, f.proj.m); glUniform2f(glGetUniformLocation(pFluidC, "uTexel"), 1.f / w, 1.f / h);
        glDrawArrays(GL_TRIANGLES, 0, 3); draws++;
        glDisable(GL_BLEND); glClearColor(0, 0, 0, 0);
      }
      glBindFramebuffer(GL_FRAMEBUFFER, fbOut); glViewport(0, 0, w, h);
    }
    if (f.glass && !f.glass->empty()) {   // window glass, over everything lit (depth-tested, no depth write)
      glBindFramebuffer(GL_FRAMEBUFFER, fbOut); glUseProgram(pGlass);
      glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDisable(GL_CULL_FACE);
      glUniformMatrix4fv(glGetUniformLocation(pGlass, "uView"), 1, GL_FALSE, f.view.m); glUniformMatrix4fv(glGetUniformLocation(pGlass, "uProj"), 1, GL_FALSE, f.proj.m);
      glUniform3fv(glGetUniformLocation(pGlass, "uOrigin"), 1, f.origin);
      glBindVertexArray(glVAO); glBindBuffer(GL_ARRAY_BUFFER, glVBO); glBufferData(GL_ARRAY_BUFFER, f.glass->size() * 4, f.glass->data(), GL_STREAM_DRAW);
      glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(f.glass->size() / 6)); draws++;
      glDisable(GL_BLEND); glDepthMask(GL_TRUE); glBindVertexArray(emptyVAO);
    }
    gpuprof::mark(gpuprof::P_LIGHT);
    if (f.postScene) { f.postScene(fbOut, tOutDepth, w, h); glBindFramebuffer(GL_FRAMEBUFFER, fbOut); glViewport(0, 0, w, h); glEnable(GL_DEPTH_TEST); }
    gpuprof::mark(gpuprof::P_CLOUDS);
    // overlays
    glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); glUseProgram(pLine);
    glUniformMatrix4fv(glGetUniformLocation(pLine, "uVP"), 1, GL_FALSE, f.vp.m); glUniform1f(glGetUniformLocation(pLine, "uPt"), 0.02f * f.proj.m[5] * h / 2);
    glEnable(GL_PROGRAM_POINT_SIZE); glBindVertexArray(lineVAO); glBindBuffer(GL_ARRAY_BUFFER, lineBuf);
    for (auto& ls : f.lines) {
      if (ls.pts.empty()) continue;
      if (ls.depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
      if (ls.depth) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
      glUniform1f(glGetUniformLocation(pLine, "uPt"), ls.size * f.proj.m[5] * h / 2);
      glBufferData(GL_ARRAY_BUFFER, ls.pts.size() * 4, ls.pts.data(), GL_STREAM_DRAW);
      glUniform4fv(glGetUniformLocation(pLine, "uColor"), 1, ls.color); glUniform1f(glGetUniformLocation(pLine, "uRound"), ls.points ? 1.f : 0.f);
      glDrawArrays(ls.points ? GL_POINTS : GL_LINES, 0, (GLsizei)ls.pts.size() / 3);
    }
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE); glDisable(GL_DEPTH_TEST); glBindVertexArray(0);
    // present into the window viewport: bloom + FXAA, or a plain copy
    if (post && pPost && pBright && pBlur9) {
      int qw = std::max(1, w / 4), qh = std::max(1, h / 4);
      if (bW != qw || bH != qh) {
        for (int k = 0; k < 2; k++) {
          if (tB[k]) glDeleteTextures(1, &tB[k]); if (fbB[k]) glDeleteFramebuffers(1, &fbB[k]);
          glGenTextures(1, &tB[k]); glBindTexture(GL_TEXTURE_2D, tB[k]); glTexImage2D(GL_TEXTURE_2D, 0, 0x881A, qw, qh, 0, GL_RGBA, GL_FLOAT, nullptr);   // RGBA16F
          glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
          glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
          glGenFramebuffers(1, &fbB[k]); glBindFramebuffer(GL_FRAMEBUFFER, fbB[k]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tB[k], 0);
        }
        bW = qw; bH = qh;
      }
      glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glBindVertexArray(emptyVAO);
      glBindTexture(GL_TEXTURE_2D, tOut); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      glBindFramebuffer(GL_FRAMEBUFFER, fbB[0]); glViewport(0, 0, qw, qh); glUseProgram(pBright);
      bindTex(0, tOut, glGetUniformLocation(pBright, "uSrc")); glUniform2f(glGetUniformLocation(pBright, "uPx"), 1.0f / w, 1.0f / h); glDrawArrays(GL_TRIANGLES, 0, 3);
      glUseProgram(pBlur9);
      for (int pass = 0; pass < 2; pass++) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbB[1]); bindTex(0, tB[0], glGetUniformLocation(pBlur9, "uSrc")); glUniform2f(glGetUniformLocation(pBlur9, "uDir"), (1.5f + pass) / qw, 0); glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindFramebuffer(GL_FRAMEBUFFER, fbB[0]); bindTex(0, tB[1], glGetUniformLocation(pBlur9, "uSrc")); glUniform2f(glGetUniformLocation(pBlur9, "uDir"), 0, (1.5f + pass) / qh); glDrawArrays(GL_TRIANGLES, 0, 3);
      }
      glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(vx, vy, w, h); glUseProgram(pPost);
      bindTex(0, tOut, glGetUniformLocation(pPost, "uSrc")); bindTex(1, tB[0], glGetUniformLocation(pPost, "uBloom"));
      glUniform2f(glGetUniformLocation(pPost, "uPx"), 1.0f / w, 1.0f / h); glUniform1f(glGetUniformLocation(pPost, "uBloomK"), bloom); glUniform1f(glGetUniformLocation(pPost, "uFxaa"), fxaa ? 1.f : 0.f);
      glDrawArrays(GL_TRIANGLES, 0, 3); glBindVertexArray(0); glUseProgram(0); glActiveTexture(GL_TEXTURE0);
    } else {
      glBindFramebuffer(GL_READ_FRAMEBUFFER, fbOut); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
      glBlitFramebuffer(0, 0, w, h, vx, vy, vx + w, vy + h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    gpuprof::mark(gpuprof::P_END);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  }
};
