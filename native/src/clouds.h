// AtomicsVoxelEngine native — procedural volumetric clouds (raymarched, GPU only).
//
// Approach after shuya-tamaru/volmetric_cloud: a slab of cloud between uBase and uTop metres, density from tileable
// Perlin-Worley noise (a 3D texture built once at start-up), shaped by a large-scale coverage field and a height
// profile, eroded by finer noise; light marched toward the sun with Beer's law plus a powder term and a two-lobe phase
// function. The march runs at half resolution, stops at the scene depth (so mountains and props cut the clouds
// correctly, and flying into the slab puts you inside them), and is blended over the lit scene. No CPU work per frame.
#pragma once
#include "glload.h"
#include "jobs.h"
#include <vector>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>

#ifndef GL_TEXTURE_3D
#define GL_TEXTURE_3D 0x806F
#endif
namespace clouds {

static const char* VS = R"(#version 450
out vec2 vUv; void main(){ vec2 p = vec2(float((gl_VertexID<<1)&2), float(gl_VertexID&2)); vUv = p; gl_Position = vec4(p*2.0-1.0, 0.0, 1.0); })";

static const char* MARCH_FS = R"(#version 450
in vec2 vUv; out vec4 oCol;
uniform sampler3D uNoise; uniform sampler2D uDepth, uHist; uniform mat4 uPrevVP; uniform int uFrame; uniform float uFull;
uniform mat4 uInvProj; uniform mat3 uInvViewRot;
uniform vec3 uCam, uSun, uSunCol, uSkyHor, uSkyZen; uniform float uTime, uBase, uTop, uCover, uDensity; uniform vec2 uWind, uPx;
float h12(vec2 p){ return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float remap(float v, float a, float b, float c, float d){ return c + (v - a) / (b - a) * (d - c); }
float density(vec3 p, bool cheap){
  float hf = (p.y - uBase) / (uTop - uBase); if (hf <= 0.0 || hf >= 1.0) return 0.0;
  vec2 w = p.xz + uWind * uTime;
  float weather = texture(uNoise, vec3(w * 0.00005, 0.37)).g;                     // large-scale coverage
  float cov = clamp(remap(weather, 1.0 - uCover - 0.18, 1.0 - uCover + 0.32, 0.0, 1.0), 0.0, 1.0);
  float prof = smoothstep(0.0, 0.12, hf) * smoothstep(1.0, 0.35 + 0.35 * cov, hf);   // flat bases, rounded tops
  vec4 n = texture(uNoise, vec3(w.x, p.y * 1.3, w.y) * 0.00062);
  float shape = n.r;                                                               // Perlin-Worley
  float base = clamp(remap(shape * prof, 1.0 - cov, 1.0, 0.0, 1.0), 0.0, 1.0);
  if (base <= 0.0 || cheap) return base * uDensity;
  float detail = texture(uNoise, vec3(w.x, p.y, w.y) * 0.0071 + vec3(uTime * 0.004)).b;   // Worley erosion
  float d = clamp(remap(base, detail * 0.32 * (1.0 - hf * 0.5), 1.0, 0.0, 1.0), 0.0, 1.0);
  return d * uDensity;
}
float hg(float c, float g){ float g2 = g * g; return (1.0 - g2) / (4.0 * 3.14159265 * pow(1.0 + g2 - 2.0 * g * c, 1.5)); }
void main(){
  float d = texture(uDepth, vUv).r;
  vec3 vd = (uInvProj * vec4(vUv * 2.0 - 1.0, 1.0, 1.0)).xyz; vec3 D = normalize(uInvViewRot * normalize(vd));
  float tScene = 1e9;
  if (d < 1.0) { vec4 v = uInvProj * vec4(vUv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0); tScene = length(v.xyz / v.w); }
  // ray vs slab
  float t0, t1;
  if (abs(D.y) < 1e-4) { if (uCam.y < uBase || uCam.y > uTop) { oCol = vec4(0.0); return; } t0 = 0.0; t1 = 30000.0; }
  else { float a = (uBase - uCam.y) / D.y, b = (uTop - uCam.y) / D.y; t0 = max(min(a, b), 0.0); t1 = max(a, b); }
  t1 = min(t1, min(tScene, 30000.0));
  if (t1 <= t0) { oCol = vec4(0.0); return; }
  // temporal: march one pixel of each 2x2 block per frame, reproject the other three from last frame (by direction:
  // the clouds are far away, the view matrix is rotation-only)
  ivec2 px = ivec2(gl_FragCoord.xy);
  if (uFull < 0.5 && ((px.x & 1) + 2 * (px.y & 1)) != (uFrame & 3)) {
    vec4 c = uPrevVP * vec4(D * 1000.0, 1.0);
    if (c.w > 0.0) { vec2 uv = c.xy / c.w * 0.5 + 0.5; if (uv.x > 0.0 && uv.y > 0.0 && uv.x < 1.0 && uv.y < 1.0) { oCol = texture(uHist, uv); return; } }
  }
  const int N = 56; float len = t1 - t0, dt = len / float(N);
  dt = max(dt, 12.0); int steps = min(N, int(ceil(len / dt)));
  float t = t0 + dt * h12(gl_FragCoord.xy + fract(uTime) * 61.0);
  float cosT = dot(D, uSun), ph = mix(hg(cosT, 0.6), hg(cosT, -0.25), 0.3) * 4.0 * 3.14159265;
  vec3 acc = vec3(0.0); float T = 1.0;
  vec3 amb = mix(uSkyHor, vec3(0.75, 0.8, 0.9), 0.5) * 1.25;
  for (int i = 0; i < 96 && i < steps; i++) {
    vec3 p = uCam + D * t;
    float s = density(p, true);   // cheap probe first: empty space takes double steps
    if (s <= 0.0) { t += dt * 2.0; continue; }
    s = density(p, false);
    if (s > 0.001) {
      // light toward the sun: 5 cheap samples
      float od = 0.0; float ls = (uTop - uBase) * 0.09;
      for (int k = 1; k <= 5; k++) od += density(p + uSun * ls * float(k) * float(k) * 0.5, k > 2) * ls * float(k);
      float beer = exp(-od * 0.018), powder = 1.0 - exp(-od * 0.036);
      float hf = clamp((p.y - uBase) / (uTop - uBase), 0.0, 1.0);
      vec3 L = uSunCol * beer * mix(1.0, powder * 2.0, 0.5) * (0.5 + ph) * 0.95 + amb * (0.75 + 0.6 * hf);
      float a = 1.0 - exp(-s * dt * 0.02);
      acc += T * a * L; T *= 1.0 - a;
      if (T < 0.02) break;
    }
    t += dt;
  }
  // aerial perspective: distant clouds sink into the horizon haze
  float fog = 1.0 - exp(-max(t0, 0.0) * 0.00011);
  acc = mix(acc, uSkyHor * (1.0 - T), fog);
  oCol = vec4(acc, 1.0 - T);
})";

static const char* COMP_FS = R"(#version 450
in vec2 vUv; out vec4 oCol; uniform sampler2D uC;
void main(){ vec4 c = texture(uC, vUv); vec3 col = 1.0 - exp(-(c.rgb / max(c.a, 0.02)) * 1.25);   // marched colour is premultiplied
  col = pow(col, vec3(1.0 / 2.2)); oCol = vec4(col, c.a); })";

// tileable value-free noises for the 3D texture
struct NoiseGen {
  static uint32_t h(uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
  static float r01(uint32_t x) { return (h(x) >> 8) * (1.0f / 16777216.0f); }
  static int wrap(int a, int p) { a %= p; return a < 0 ? a + p : a; }
  // Worley (1 - nearest distance) with period p cells over the unit cube
  static float worley(float x, float y, float z, int p, uint32_t seed) {
    float fx = x * p, fy = y * p, fz = z * p; int ix = (int)std::floor(fx), iy = (int)std::floor(fy), iz = (int)std::floor(fz); float best = 9;
    for (int dz = -1; dz <= 1; dz++) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
      int cx = ix + dx, cy = iy + dy, cz = iz + dz; uint32_t k = seed ^ (uint32_t)(wrap(cx, p) * 73856093) ^ (uint32_t)(wrap(cy, p) * 19349663) ^ (uint32_t)(wrap(cz, p) * 83492791);
      float px = cx + r01(k), py = cy + r01(k + 1), pz = cz + r01(k + 2), ddx = px - fx, ddy = py - fy, ddz = pz - fz;
      best = std::min(best, ddx * ddx + ddy * ddy + ddz * ddz);
    }
    return 1.0f - std::min(1.0f, std::sqrt(best));
  }
  static float grad(uint32_t k, float x, float y, float z) { switch (h(k) % 12) { case 0: return x + y; case 1: return -x + y; case 2: return x - y; case 3: return -x - y; case 4: return x + z; case 5: return -x + z; case 6: return x - z; case 7: return -x - z; case 8: return y + z; case 9: return -y + z; case 10: return y - z; default: return -y - z; } }
  static float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }
  static float perlin(float x, float y, float z, int p, uint32_t seed) {
    float fx = x * p, fy = y * p, fz = z * p; int ix = (int)std::floor(fx), iy = (int)std::floor(fy), iz = (int)std::floor(fz); float u = fx - ix, v = fy - iy, w = fz - iz;
    auto G = [&](int a, int b, int c, float ox, float oy, float oz) { uint32_t k = seed ^ (uint32_t)(wrap(a, p) * 73856093) ^ (uint32_t)(wrap(b, p) * 19349663) ^ (uint32_t)(wrap(c, p) * 83492791); return grad(k, ox, oy, oz); };
    float a = G(ix, iy, iz, u, v, w), b = G(ix + 1, iy, iz, u - 1, v, w), c = G(ix, iy + 1, iz, u, v - 1, w), d = G(ix + 1, iy + 1, iz, u - 1, v - 1, w);
    float e = G(ix, iy, iz + 1, u, v, w - 1), f = G(ix + 1, iy, iz + 1, u - 1, v, w - 1), g = G(ix, iy + 1, iz + 1, u, v - 1, w - 1), hh = G(ix + 1, iy + 1, iz + 1, u - 1, v - 1, w - 1);
    float su = fade(u), sv = fade(v), sw = fade(w);
    float x1 = a + (b - a) * su, x2 = c + (d - c) * su, x3 = e + (f - e) * su, x4 = g + (hh - g) * su;
    float y1 = x1 + (x2 - x1) * sv, y2 = x3 + (x4 - x3) * sv; return y1 + (y2 - y1) * sw;
  }
};

struct System {
  GLuint pMarch = 0, pComp = 0, noise = 0, fbs[2] = {}, texs[2] = {}, vao = 0; int cw = 0, ch = 0, cur = 0, frameNo = 0; float prevVP[16] = {}; double prevCam[3] = { 1e18, 0, 0 }; bool histOk = false;
  bool on = true; double base = 220, top = 480, cover = 0.58, densityK = 1.0;
  static constexpr int NS = 96;
  bool init(std::string& err) {
    pMarch = compileProgram(VS, MARCH_FS, err); if (!pMarch) return false;
    pComp = compileProgram(VS, COMP_FS, err); if (!pComp) return false;
    glGenVertexArrays(1, &vao);
    // 96^3 RGBA8: r = Perlin-Worley shape, g = low-frequency coverage, b = Worley detail
    std::vector<uint8_t> t((size_t)NS * NS * NS * 4);
    jobs().parallel_for(NS, [&](int z, int) {
      for (int y = 0; y < NS; y++) for (int x = 0; x < NS; x++) {
        float fx = (x + 0.5f) / NS, fy = (y + 0.5f) / NS, fz = (z + 0.5f) / NS;
        float pn = 0, amp = 1, sum = 0; for (int o = 0; o < 4; o++) { pn += NoiseGen::perlin(fx, fy, fz, 4 << o, 11 + o) * amp; sum += amp; amp *= 0.5f; } pn = pn / sum * 0.5f + 0.5f;
        float w1 = NoiseGen::worley(fx, fy, fz, 4, 101), w2 = NoiseGen::worley(fx, fy, fz, 8, 102), w3 = NoiseGen::worley(fx, fy, fz, 16, 103);
        float wf = w1 * 0.625f + w2 * 0.25f + w3 * 0.125f;
        float pw = std::clamp(pn + (wf - 1.0f) * -0.0f, 0.0f, 1.0f); pw = std::clamp((pn - (1.0f - wf)) / (1.0f - (1.0f - wf) + 1e-3f), 0.0f, 1.0f) * 0.55f + wf * 0.45f;
        float cv = 0; amp = 1; sum = 0; for (int o = 0; o < 3; o++) { cv += NoiseGen::perlin(fx, fy, fz, 2 << o, 201 + o) * amp; sum += amp; amp *= 0.5f; } cv = cv / sum * 0.5f + 0.5f;
        float dt = NoiseGen::worley(fx, fy, fz, 8, 301) * 0.6f + NoiseGen::worley(fx, fy, fz, 16, 302) * 0.3f + NoiseGen::worley(fx, fy, fz, 32, 303) * 0.1f;
        uint8_t* o = &t[(((size_t)z * NS + y) * NS + x) * 4];
        o[0] = (uint8_t)(std::clamp(pw, 0.f, 1.f) * 255); o[1] = (uint8_t)(std::clamp(cv, 0.f, 1.f) * 255); o[2] = (uint8_t)(std::clamp(dt, 0.f, 1.f) * 255); o[3] = 255;
      }
    });
    glGenTextures(1, &noise); glBindTexture(GL_TEXTURE_3D, noise);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, NS, NS, NS, 0, GL_RGBA, GL_UNSIGNED_BYTE, t.data());
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_REPEAT); glTexParameteri(GL_TEXTURE_3D, 0x8072 /*WRAP_R*/, GL_REPEAT);
    return true;
  }
  // after the scene is lit into `outFb` (w x h), with its depth texture `depthTex`
  void render(GLuint outFb, GLuint depthTex, int w, int h, const float* vp, const float* invProj, const float* invViewRot, const double* cam,
              const float* sun, const float* sunCol, const float* skyHor, const float* skyZen, double time) {
    if (!on) return;
    int hw = std::max(1, w / 2), hh = std::max(1, h / 2);
    if (hw != cw || hh != ch) {
      for (int k = 0; k < 2; k++) {
        if (texs[k]) glDeleteTextures(1, &texs[k]); if (fbs[k]) glDeleteFramebuffers(1, &fbs[k]);
        glGenTextures(1, &texs[k]); glBindTexture(GL_TEXTURE_2D, texs[k]); glTexImage2D(GL_TEXTURE_2D, 0, 0x881A /*RGBA16F*/, hw, hh, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &fbs[k]); glBindFramebuffer(GL_FRAMEBUFFER, fbs[k]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texs[k], 0);
      }
      cw = hw; ch = hh; histOk = false;
    }
    // full march when there is no usable history: first frame, a jump, or inside the cloud layer (parallax)
    double mv = std::sqrt((cam[0] - prevCam[0]) * (cam[0] - prevCam[0]) + (cam[1] - prevCam[1]) * (cam[1] - prevCam[1]) + (cam[2] - prevCam[2]) * (cam[2] - prevCam[2]));
    bool full = !histOk || mv > 25.0 || (cam[1] > base - 40 && cam[1] < top + 40);
    int prev = cur; cur ^= 1; GLuint fb = fbs[cur], tex = texs[cur];
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glBindVertexArray(vao);
    glBindFramebuffer(GL_FRAMEBUFFER, fb); glViewport(0, 0, hw, hh);
    glUseProgram(pMarch);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_3D, noise); glUniform1i(glGetUniformLocation(pMarch, "uNoise"), 0);
    glActiveTexture(GL_TEXTURE0 + 1); glBindTexture(GL_TEXTURE_2D, depthTex); glUniform1i(glGetUniformLocation(pMarch, "uDepth"), 1);
    glUniformMatrix4fv(glGetUniformLocation(pMarch, "uInvProj"), 1, GL_FALSE, invProj); glUniformMatrix3fv(glGetUniformLocation(pMarch, "uInvViewRot"), 1, GL_FALSE, invViewRot);
    float c3[3] = { (float)cam[0], (float)cam[1], (float)cam[2] };
    glUniform3fv(glGetUniformLocation(pMarch, "uCam"), 1, c3); glUniform3fv(glGetUniformLocation(pMarch, "uSun"), 1, sun);
    float sc[3] = { sunCol[0] * 1.6f, sunCol[1] * 1.55f, sunCol[2] * 1.45f }; glUniform3fv(glGetUniformLocation(pMarch, "uSunCol"), 1, sc);
    glUniform3fv(glGetUniformLocation(pMarch, "uSkyHor"), 1, skyHor); glUniform3fv(glGetUniformLocation(pMarch, "uSkyZen"), 1, skyZen);
    glUniform1f(glGetUniformLocation(pMarch, "uTime"), (float)std::fmod(time, 100000.0)); glUniform1f(glGetUniformLocation(pMarch, "uBase"), (float)base); glUniform1f(glGetUniformLocation(pMarch, "uTop"), (float)top);
    glUniform1f(glGetUniformLocation(pMarch, "uCover"), (float)cover); glUniform1f(glGetUniformLocation(pMarch, "uDensity"), (float)densityK);
    glActiveTexture(GL_TEXTURE0 + 2); glBindTexture(GL_TEXTURE_2D, texs[prev]); glUniform1i(glGetUniformLocation(pMarch, "uHist"), 2);
    glUniformMatrix4fv(glGetUniformLocation(pMarch, "uPrevVP"), 1, GL_FALSE, prevVP); glUniform1i(glGetUniformLocation(pMarch, "uFrame"), frameNo++); glUniform1f(glGetUniformLocation(pMarch, "uFull"), full ? 1.f : 0.f);
    glUniform2f(glGetUniformLocation(pMarch, "uWind"), 6.0f, 2.5f); glUniform2f(glGetUniformLocation(pMarch, "uPx"), 1.0f / hw, 1.0f / hh);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    // composite over the scene (premultiplied)
    glBindFramebuffer(GL_FRAMEBUFFER, outFb); glViewport(0, 0, w, h);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(pComp); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex); glUniform1i(glGetUniformLocation(pComp, "uC"), 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND); glBindVertexArray(0); glActiveTexture(GL_TEXTURE0);
    memcpy(prevVP, vp, sizeof prevVP); prevCam[0] = cam[0]; prevCam[1] = cam[1]; prevCam[2] = cam[2]; histOk = true;
  }
};

} // namespace clouds
