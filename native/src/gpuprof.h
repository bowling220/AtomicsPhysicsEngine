// AtomicsVoxelEngine native — GPU pass timing with timestamp queries (no stalls: results are read 3 frames later).
// mark(k) records a timestamp; pass k's time is mark(k) - previous mark in the same frame. Smoothed ms in ms[k].
#pragma once
#include "glload.h"
#include <cstring>

#ifndef GL_TIMESTAMP
#define GL_TIMESTAMP 0x8E28
#endif
#ifndef GL_QUERY_RESULT
#define GL_QUERY_RESULT 0x8866
#endif
#ifndef GL_QUERY_RESULT_AVAILABLE
#define GL_QUERY_RESULT_AVAILABLE 0x8867
#endif

namespace gpuprof {
enum { P_BEGIN, P_GBUF, P_TERRAIN, P_GRASS, P_LIGHT, P_CLOUDS, P_END, P_N };
inline const char* name(int k) { static const char* n[P_N] = { "begin", "gbuffer", "terrain", "grass", "light+water", "clouds", "post" }; return n[k]; }
struct Prof {
  static constexpr int F = 4;
  GLuint q[F][P_N] = {}; bool used[F][P_N] = {}; int frame = 0; bool init = false;
  double ms[P_N] = {}, total = 0; int last = -1;
  void mark(int k) {
    if (!init) { for (int f = 0; f < F; f++) glGenQueries(P_N, q[f]); init = true; }
    int f = frame % F; glQueryCounter(q[f][k], GL_TIMESTAMP); used[f][k] = true;
  }
  void endFrame() {
    if (!init) return;
    frame++;
    int f = frame % F;   // oldest slot: read it before it is reused
    if (!used[f][P_BEGIN] || !used[f][P_END]) { memset(used[f], 0, sizeof used[f]); return; }
    GLint av = 0; glGetQueryObjectiv(q[f][P_END], GL_QUERY_RESULT_AVAILABLE, &av);
    if (av) {
      GLuint64 t[P_N] = {}; for (int k = 0; k < P_N; k++) if (used[f][k]) glGetQueryObjectui64v(q[f][k], GL_QUERY_RESULT, &t[k]);
      GLuint64 prev = t[P_BEGIN];
      for (int k = 1; k < P_N; k++) { if (!used[f][k]) { ms[k] *= 0.9; continue; } double d = (t[k] - prev) / 1e6; ms[k] = ms[k] * 0.9 + d * 0.1; prev = t[k]; }
      double tt = (t[P_END] - t[P_BEGIN]) / 1e6; total = total * 0.9 + tt * 0.1;
    }
    memset(used[f], 0, sizeof used[f]);
  }
};
inline Prof& P() { static Prof p; return p; }
inline void mark(int k) { P().mark(k); }
}
