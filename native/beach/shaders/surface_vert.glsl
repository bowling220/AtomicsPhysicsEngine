// The only geometry in the scene: a fan of rings round the camera, spaced so triangles stay about equal on screen, from
// under your feet to the horizon. Each vertex reads the top surface (sand, or the water on it). No cracks, no LOD seams.
#include "view.glsl"
layout(location = 0) out vec2 vP; layout(location = 1) out vec2 vR;
#include "rings.glsl"
void main() {
  int ring = ringOf(gl_InstanceIndex + (gl_VertexIndex & 1)), sg = segOf(gl_VertexIndex >> 1, ring);
  float a = pc.g.azMid + pc.g.azHalf * (2.0 * float(sg) / float(SEG) - 1.0), r = radius(ring);
  footG = max(DX, 0.6 * max(radius(ring + 1) - r, r * 2.0 * pc.g.azHalf / float(SEG)));
  vec2 p = pc.g.cam.xz + r * vec2(sin(a), cos(a)); bool ready = MAP == 2 && pc.k == 0u; float y = ready ? uintBitsToFloat(pc.g.TSH.d[2097152 + sg + (SEG + 1) * ring]) : height(p); vR = r * vec2(sin(a), cos(a));
#ifdef COARSE   // open water a few metres away: one colour for two pixels side by side. Its ripples never show it, and water is the dearest thing to draw
  float wet = inWin(p) ? bil(pc.g.DS, p).x : -1.0; gl_PrimitiveShadingRateEXT = pc.g.opt[5].w > 0.5 && r > 2.5 && r < 90.0 && y - wet > 0.06 && pc.k == 0u ? gl_ShadingRateFlag2HorizontalPixelsEXT : 0;
#endif
  if (!ready && r > 6.0 && inWin(p) && (MAP != 2 || r < 60.0)) { vec2 d = vec2(sin(a), cos(a)) * 0.5 * (radius(ring + 1) - r); y = 0.5 * y + 0.25 * (height(p + d) + height(p - d)); }   // far rings are wider than a steep wave front: average, or it turns into a saw
  vec3 v = (MAP == 2 ? placeAt(p, y) : vec3(p.x, y, p.y)) - pc.g.cam; vP = p;
  gl_Position = shifted(vec4(dot(v, pc.g.right) * pc.g.fx, -dot(v, pc.g.up) * pc.g.fy, 0.015, dot(v, pc.g.fwd)));   // reversed depth, no far plane
}
