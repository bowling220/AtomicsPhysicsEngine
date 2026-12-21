// Leaves, needles, grass and bark. Light also comes through a leaf from behind; the trees' own shadow map darkens the inside of a
// crown. Drawn twice. treecover.frag finds out only where leaves are and how far away (COVER); tree.frag then works out the
// light, and only for what is in front, so the many leaves hidden behind others cost next to nothing. Both must cut the leaves
// out alike: only the first pass does.
#include "shade.glsl"
#ifdef COVER
#define CUT(x)      \
  {                 \
    if (x) discard; \
  }
#define CUTDONE return vec4(0.0)
#else
#define CUT(x) \
  {}
#define CUTDONE
#endif
layout(location = 0) in vec3 vP;
layout(location = 1) in vec3 vN;
layout(location = 2) in vec2 vT;
layout(location = 3) in float vO;
layout(location = 4) in flat ivec2 vL;
layout(location = 5) in flat vec4 vH;
layout(location = 6) in float vS;
layout(location = 7) in vec4 vW;
layout(location = 8) in flat vec3 vB;
layout(location = 0) out vec4 o;

// a burning tree. vB: how much is burnt, how hot, height of its top (0: it has never burnt). leaf: its own number, or -1 for
// wood. Returns the glow
vec3 treeBurnt(float leaf, inout vec3 alb, inout vec3 N, inout float thin) {
  if (vB.z <= 0.0) return vec3(0.0);
  float part = clamp((vP.y - vH.w) / max(vB.z, 1.0), 0.0, 1.0);
  if (leaf < 0.0)
    return charred(vP / 0.055, smoothstep(0.0, 0.18, vB.x * 1.6 - 0.40 * part + 0.16 * (n3(vP * 5.0) - 0.5)),
                   min(vB.y, 1.0) * (1.0 - 0.5 * part), alb, N);
  float left = leafLeft(vB.x, part, leaf), dead = smoothstep(0.30, 0.05, left);
  alb = mix(alb, vec3(0.016, 0.013, 0.010), dead);
  thin *= 1.0 - dead;
  float rim = smoothstep(0.12, 0.0, left) * min(vB.y, 1.0);
  return vec3(6.0, 1.5, 0.16) * rim * smoothstep(0.35, 0.8, n3(vP * 16.0 + vec3(0.0, pc.g.time, 0.0)));
}

#include "palmlook.glsl"
#include "broadlook.glsl"
#include "fieldlook.glsl"

void main() {
  if (palm(vL.y)) {
    o = palmLit();
    return;
  }
  if (broad(vL.y)) {
    o = broadLit();
    return;
  }
  if (laid(vL.y)) {
    o = fieldLit();
    return;
  }
  cloudy = cloudLight(vP);
  int kind = vL.y;
#ifdef COVER
  if (fineGrass(vL.y)) {
    o = vec4(0.0);
    return;
  }
#endif
  if (fineGrass(vL.y)) {
    // vH: how tall, tint, size of the tuft; vW: the tuft's own numbers, the blade's
    vec3 S = pc.g.sun, N = normalize(vN), V = normalize(pc.g.cam - vP);
    if (dot(N, V) < 0.0) N = -N;
    float s = vT.y, tall = smoothstep(1.6, 2.6, vH.z), low = smoothstep(0.0, 0.55, s);
    float dry = max(step(mix(0.80, 0.52, tall), vW.w), smoothstep(0.62 + 0.5 * vH.y, 1.15, s + 0.25 * vW.x)),
          old_ = step(0.93, vW.w);
    vec3 green = mix(vec3(0.075, 0.105, 0.030), vec3(0.120, 0.145, 0.060), tall * 0.8 + 0.2 * vW.y);
    green *= mix(vec3(1.18, 1.00, 0.72), vec3(0.82, 1.00, 0.95), vH.y);
    {
      vec4 c = PL.clime;
      green *= mix(mix(vec3(1.0), vec3(0.68, 0.95, 0.70), c.y), vec3(0.95, 1.10, 0.85), c.z);
      dry = max(dry * (1.0 - 0.75 * max(c.y, c.z)), c.x * step(vW.w, 0.75));
    }
    vec3 straw = mix(vec3(0.285, 0.225, 0.118), vec3(0.200, 0.160, 0.095), old_);
    vec3 alb = mix(green, straw, 0.85 * dry);
    alb = mix(vec3(0.190, 0.165, 0.092), alb, smoothstep(0.02, 0.30, s)) * (0.80 + 0.40 * vH.x) *
          (1.0 - 0.18 * smoothstep(0.35, 0.0, abs(vT.x)));
    if (vL.x > 0) {  // a crop: wheat with its ears, lavender, young leaves, stubble
      if (vL.x == 1) {
        alb = mix(vec3(0.235, 0.185, 0.075), vec3(0.430, 0.310, 0.120), smoothstep(0.1, 0.8, s));
        alb = mix(alb, vec3(0.470, 0.335, 0.140) * (0.75 + 0.5 * step(0.5, fract(s * 34.0 + 0.5 * sign(vT.x)))),
                  smoothstep(0.70, 0.78, s));
      } else if (vL.x == 2)
        alb = mix(vec3(0.105, 0.130, 0.070), mix(vec3(0.185, 0.105, 0.330), vec3(0.300, 0.190, 0.470), vW.w),
                  smoothstep(0.52, 0.64, s));
      else if (vL.x == 3) alb = mix(vec3(0.050, 0.095, 0.022), vec3(0.120, 0.190, 0.045), 0.5 * s + 0.5 * vW.w);
      else alb = mix(vec3(0.250, 0.190, 0.095), vec3(0.420, 0.335, 0.180), vW.w);
      alb *= 0.82 + 0.36 * vH.x;
    }
    vec3 coal = vec3(0.0);
    if (vO > 0.02) {
      alb = mix(alb, vec3(0.018, 0.016, 0.014), min(fract(vO * 0.4999) * 1.6, 1.0));
      if (vO >= 2.0) coal = vec3(5.5, 1.5, 0.15) * smoothstep(0.35, 1.0, s) * (0.3 + 0.7 * vW.w);
    }
    vec2 lit = landLight(vP.xz);
    float v = S.y > 0.01 ? lit.x * woodShade(vP.xz) : 0.0, d = dot(N, S), deep = mix(0.42, 1.0, low);
    if (v > 0.0 && inWinBy(vP.xz, DX, DX) && pc.g.opt[1].x > 0.0) v *= uintBitsToFloat(pc.g.SHD.d[idx(ivec2(floor(vP.xz / DX)))]);
    vec3 sunC = sunlight() * v * deep, amb = ambient() * lit.y, H = normalize(S + V),
         col = alb / PI *
               (sunC * max(d, 0.0) + amb * (0.35 + 0.65 * low) * (0.70 + 0.30 * abs(N.y)) +
                flatColour(vec3(0.0)) * (sunlight() * max(S.y, 0.0) * 0.6 * lit.x + amb) * 0.35 * (1.0 - 0.5 * s));
    col += alb * vec3(1.35, 1.45, 0.45) / PI * sunC * max(-d, 0.0) * 0.75 * (1.0 - 0.6 * dry) +
           sunC * 0.030 * pow(max(dot(N, H), 0.0), 24.0) + alb / PI * 1.3 * fireLit(vP, vec3(0, 1, 0)) + coal;
    o = vec4(finish(col, vP), 1.0);
    return;
  }
  vec4 pic = pc.g.TREE.d[97 + vL.x];
  vec2 dx = dFdx(vT) * pic.y, dy = dFdy(vT) * pic.y;
  float lod = 0.5 * log2(max(min(dot(dx, dx), dot(dy, dy)) * 0.5 + max(dot(dx, dx), dot(dy, dy)) * 0.5, 1e-6)) - 0.3 +
              log2(pc.g.jit.z);
  px = max(length(dFdx(vP)), length(dFdy(vP)));
  vec4 c = plantPix(vL.x, vT, clamp(int(lod + 0.5), 0, min(int(pic.z) - 1, 6)));
  bool wood = vL.x >= 3 && vL.x <= 8;
  // nothing hangs in your face
  if (!wood && vL.y < 15) {
    float n = distance(vP, pc.g.cam);
    if (n < 1.3)
      c.a *= smoothstep(
          0.25, 1.3,
          n + 0.35 *
                  (fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715)))) - 0.5));
  }
  // a half covered pixel is there in half of the frames
  if (!wood) {
    float a = clamp((c.a - 0.45) / max(fwidth(c.a), 0.12) + 0.5, 0.0, 1.0);
    CUT(a < 0.04 + 0.92 * fract(52.9829189 * fract(dot(gl_FragCoord.xy + pc.g.jit.w * 5.588238, vec2(0.06711056, 0.00583715)))))
  }
#ifdef COVER
  o = vec4(0.0);
  return;
#endif
  vec3 alb = pow(c.rgb, vec3(2.2)), V = normalize(pc.g.cam - vP), S = pc.g.sun, N = normalize(vN);
  if (!gl_FrontFacing && wood) N = normalize(N + V * 0.2);
  float open = vO, far = distance(vP, pc.g.cam);
  if (!wood && vL.y != 23 && (vL.y < 20 || vL.y > 22)) {
    // the pictures come from many places: pull their greens together
    float grey = dot(alb, vec3(0.3, 0.6, 0.1)), bright = vL.y < 6    ? 1.05
                                                         : vL.y == 7 ? 0.46
                                                         : vL.y < 8  ? 0.66
                                                         : vL.y < 12 ? 0.52
                                                         : vL.y < 15 ? 0.46
                                                                     : 0.80;
    alb = mix(alb, (vL.y < 10 ? vec3(0.82, 1.10, 0.36) : vec3(0.84, 1.04, 0.46)) * grey, vL.y < 6 ? 0.35 : 0.80) *
          mix(vec3(0.78, 0.90, 0.80), vec3(1.22, 1.06, 0.82), vH.x) * bright;
  }
  if (wood && vL.x <= 4) {
    float grey = dot(alb, vec3(0.3, 0.6, 0.1));
    alb = mix(alb, vec3(1.06, 1.0, 0.88) * grey, 0.65) * (vL.x == 3 ? 1.7 : 0.85);
  }
  // far crowns are flat pictures without the shade between the leaves
  alb *= mix(vec3(1.0), vec3(0.40, 0.47, 0.50), smoothstep(60.0, 120.0, far));
  vec2 lit = landLight(vP.xz);  // a tree in a mountain's shadow, or deep in a valley
  float sun = 0.0, through = 0.0;
  if (S.y > 0.01) {
    float v = far < 45.0 ? treeShadeAt(vP, kind < 8 ? 0.55 : 0.10) : treeShade1(vP, kind < 8 ? 0.8 : 0.2);
    if (kind < 12) v = 0.35 + 0.65 * open;
    if (kind >= 12) v *= 0.45 + 0.55 * open;
    v *= lit.x;
    float d = dot(N, S);
    sun = v * (wood ? max(d, 0.0) : clamp((d + 0.35) / 1.35, 0.0, 1.0));
    if (!wood) through = v * (0.25 + 0.75 * max(-d, 0.0)) * (0.35 + 0.65 * pow(max(dot(-V, S), 0.0), 3.0));
  }
  float sky = (0.30 + 0.70 * open) * (0.60 + 0.40 * N.y);
  if (kind < 8) sky *= 0.65 + 0.35 * smoothstep(0.0, 6.0, vP.y - vH.w);
  sky *= lit.y;
  vec3 col = alb / PI *
             (sunlight() * sun + ambient() * sky +
              flatColour(vec3(0.3, 0.0, 0.6)) * (sunlight() * max(S.y, 0.0) * 0.5 + ambient()) * 0.5 * max(0.0, 0.5 - 0.5 * N.y));
  col += alb * vec3(1.15, 1.25, 0.45) / PI * sunlight() * through * 0.60;
  col += alb / PI * fireLit(vP, N);
  if (!wood) {
    vec3 H = normalize(S + V);
    col += sunlight() * sun * 0.018 * pow(max(dot(N, H), 0.0), 18.0);
  }
  o = vec4(finish(col, vP), 1.0);
}
