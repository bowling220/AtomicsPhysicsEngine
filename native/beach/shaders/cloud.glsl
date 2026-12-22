// Clouds with a body: a flat foot at CLOW, heaps above it as high as the cover is strong, eaten at by finer noise. sky.comp looks
// at them from below, a sixteenth of the sky at a time; upscale.comp (k = 3) goes through them when you fly near.
#include "view.glsl"
const float CLOW = 1500.0, CHIGH = 900.0, CTHICK = 0.028;

float cloudThick(vec3 P, float far) {
  // P from the planet's middle, in the camera's axes. far: metres from the eye, which decides how fine; below 0: only the shape
  float l = length(P), h = (l - PL.R - CLOW) / CHIGH;
  if (h <= 0.0 || h >= 1.0) return 0.0;
  vec3 U = P / l;
  vec3 du = vec3(U.x, U.y - 1.0, U.z);
  float less;
  vec3 dl = cloudFrom(PL.cd + PL.cx * du.x + PL.cn * du.y + PL.cz * du.z, less);
  // the same cover as cloudField, with tops of different heights
  float n1 = planetNoise(O_CLOUD + 1, dl).x, n2 = planetNoise(O_CLOUD + 2, dl).x, n3 = planetNoise(O_CLOUD + 3, dl).x;
  float n = smoothstep(
            0.50, 0.95,
            0.5 + 0.36 * n1 + 0.1872 * n2 + 0.0973 * n3 - less + 0.42 * planetNoise(O_CLOUD, dl).x + 0.35 * pc.g.opt[3].y),
        d = n * mix(0.42, 1.12, smoothstep(-0.45, 0.55, 0.6 * n2 + 0.5 * n3)) - h * h * 0.95 - 0.10 * h;
  if (d <= 0.0) return 0.0;
  if (far >= 0.0) {
    vec3 w = dl + normalize(PL.N + dl) * (h * CHIGH / PL.R);
    d -= (0.17 * abs(planetNoise(O_CLOUD + 4, w).x) + 0.13 * abs(planetNoise(O_CLOUD + 5, w).x) +
          0.07 * abs(planetNoise(O_CLOUD + 5, w + PL.cn * 0.00021).x)) *
         (0.35 + h);
    if (far < 5000.0) d -= 0.13 * abs(planetNoise(O_FINE, w).x) * smoothstep(5000.0, 2500.0, far);
    if (far < 900.0) d -= 0.06 * abs(planetNoise(O_FINE + 1, w).x) * smoothstep(900.0, 400.0, far);
  }
  return smoothstep(0.0, 0.36, d) * smoothstep(0.0, 0.16, h);
}

float hg(float m, float g) { return (1.0 - g * g) / (4.0 * PI * raised(1.0 + g * g - 2.0 * g * m, 1.5)); }

// light that a bit of cloud of thickness d at P sends to the eye, h: how high in the cloud. The second term of Ts: light that has
// bounced about inside
vec3 cloudGlow(vec3 P, float d, float h, vec3 S, vec3 light, vec3 amb, float ph) {
  // rain clouds are thick: little comes through
  light = grey(light) * (1.0 - 0.60 * pc.g.weather.y);
  amb = grey(amb);
  float way = 0.0, s = 45.0;
  for (int k = 0; k < 4; k++) {
    way += cloudThick(P + S * s, -1.0) * s;
    s *= 2.0;
  }
  way *= CTHICK;
  float Ts = exp(-way) + 0.28 * exp(-0.22 * way);
  return light * (Ts * ph * (1.0 - 0.45 * exp(-d * 6.0)) * 0.95 + 0.15 * exp(-0.10 * way)) + amb / (4.0 * PI) * (1.35 + 1.5 * h);
}
