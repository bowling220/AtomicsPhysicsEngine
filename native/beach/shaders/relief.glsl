// Real depth in a surface that is flat as a mesh. The ray from the eye goes on below the surface until it meets the height field,
// so cracks hide what is behind their edge, plates shift against each other as you walk by, and a second ray towards the sun
// finds the shadow that one part throws on another. Heights run from 0 (deepest) to 1 (level with the mesh). The height is an
// expression in `at`: how far the ray has moved along the surface, in metres. A macro, because GLSL has no function arguments.
#extension GL_EXT_control_flow_attributes : require
// how much of the sun the last surface looked at lets through to this point
float reliefSun = 1.0;

// how far a ray towards D moves along the surface while it sinks or rises by one metre. Limited where it runs almost flat
vec3 slideOf(vec3 N, vec3 D) {
  float up = dot(N, D);
  return (D - N * up) / max(up, 0.28);
}

// sinks from 0 to TALL metres. Leaves in `at` where the ray ends and in `down` how deep that is, 0 to 1
#define RELIEF(STEPS, SLIDE, TALL, HEIGHT)                       \
  {                                                              \
    float over_ = 0.0, was_ = 0.0;                               \
    [[dont_unroll]] for (int k_ = 0; k_ <= (STEPS); k_++) {      \
      down = float(k_) / float(STEPS);                           \
      at = -(SLIDE) * (TALL) * down;                             \
      float gap_ = 1.0 - (HEIGHT) - down;                        \
      if (gap_ <= 0.0) {                                         \
        down = mix(was_, down, over_ / max(over_ - gap_, 1e-5)); \
        break;                                                   \
      }                                                          \
      over_ = gap_;                                              \
      was_ = down;                                               \
    }                                                            \
    at = -(SLIDE) * (TALL) * down;                               \
  }
// climbs from there towards the sun. FROM: `at` of the point; SLIDE: slideOf the sun
#define RELIEFSUN(STEPS, FROM, SLIDE, TALL, HEIGHT)              \
  {                                                              \
    vec3 from_ = FROM;                                           \
    float hid_ = 0.0;                                            \
    [[dont_unroll]] for (int k_ = 1; k_ <= (STEPS); k_++) {      \
      float rise_ = down * (float(k_) - 0.35) / float(STEPS);    \
      at = from_ + (SLIDE) * (TALL) * rise_;                     \
      hid_ = max(hid_, ((HEIGHT) - (1.0 - down) - rise_) * 4.0); \
    }                                                            \
    at = from_;                                                  \
    reliefSun = 1.0 - clamp(hid_, 0.0, 1.0);                     \
  }
