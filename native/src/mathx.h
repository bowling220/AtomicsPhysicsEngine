// AtomicsVoxelEngine native — small math: quaternions (x,y,z,w), row-major 3x3, column-major 4x4.
#pragma once
#include <cmath>
#include <algorithm>
#include <cstring>

struct V3 { double x = 0, y = 0, z = 0; };
inline V3 v3(double x, double y, double z) { return { x, y, z }; }
inline V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V3 operator*(V3 a, double s) { return { a.x * s, a.y * s, a.z * s }; }
inline double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline double len(V3 a) { return std::sqrt(dot(a, a)); }

struct Q { double x = 0, y = 0, z = 0, w = 1; };
inline Q qmul(Q a, Q b) {
  return { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
           a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z };
}
inline Q qaxis(double x, double y, double z, double a) { double s = std::sin(a / 2); return { x * s, y * s, z * s, std::cos(a / 2) }; }
inline Q qconj(Q q) { return { -q.x, -q.y, -q.z, q.w }; }
inline Q qnorm(Q q) { double l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); if (l == 0) l = 1; return { q.x / l, q.y / l, q.z / l, q.w / l }; }

struct M3 { double m[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; double& operator[](int i) { return m[i]; } double operator[](int i) const { return m[i]; } };
inline M3 qmat(Q q) {
  M3 o; double x = q.x, y = q.y, z = q.z, w = q.w;
  o[0] = 1 - 2 * (y * y + z * z); o[1] = 2 * (x * y - z * w); o[2] = 2 * (x * z + y * w);
  o[3] = 2 * (x * y + z * w); o[4] = 1 - 2 * (x * x + z * z); o[5] = 2 * (y * z - x * w);
  o[6] = 2 * (x * z - y * w); o[7] = 2 * (y * z + x * w); o[8] = 1 - 2 * (x * x + y * y);
  return o;
}
inline V3 mul(const M3& R, V3 v) { return { R[0] * v.x + R[1] * v.y + R[2] * v.z, R[3] * v.x + R[4] * v.y + R[5] * v.z, R[6] * v.x + R[7] * v.y + R[8] * v.z }; }
inline V3 tmul(const M3& R, V3 v) { return { R[0] * v.x + R[3] * v.y + R[6] * v.z, R[1] * v.x + R[4] * v.y + R[7] * v.z, R[2] * v.x + R[5] * v.y + R[8] * v.z }; }
inline M3 m3inv(const M3& m) {
  double a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], f = m[5], g = m[6], h = m[7], i = m[8];
  double A = e * i - f * h, B = -(d * i - f * g), C = d * h - e * g, id = 1 / (a * A + b * B + c * C);
  M3 o; double v[9] = { A, -(b * i - c * h), (b * f - c * e), B, (a * i - c * g), -(a * f - c * d), C, -(a * h - b * g), (a * e - b * d) };
  for (int k = 0; k < 9; k++) o[k] = v[k] * id; return o;
}
inline M3 RART(const M3& R, const M3& A) {   // R * A * R^T
  M3 t, o;
  for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) t[r * 3 + c] = R[r * 3] * A[c] + R[r * 3 + 1] * A[3 + c] + R[r * 3 + 2] * A[6 + c];
  for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o[r * 3 + c] = t[r * 3] * R[c * 3] + t[r * 3 + 1] * R[c * 3 + 1] + t[r * 3 + 2] * R[c * 3 + 2];
  return o;
}

struct M4 { float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }; };
inline M4 perspective(double fovy, double aspect, double n, double f) {
  M4 o; double t = 1 / std::tan(fovy / 2), nf = 1 / (n - f);
  float v[16] = { float(t / aspect), 0, 0, 0, 0, float(t), 0, 0, 0, 0, float((f + n) * nf), -1, 0, 0, float(2 * f * n * nf), 0 };
  memcpy(o.m, v, sizeof v); return o;
}
inline M4 mul4(const M4& a, const M4& b) {
  M4 o; for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) { float s = 0; for (int k = 0; k < 4; k++) s += a.m[k * 4 + r] * b.m[c * 4 + k]; o.m[c * 4 + r] = s; }
  return o;
}
inline M4 inv4(const M4& A) {
  const float* a = A.m; M4 O; float* o = O.m;
  float a00 = a[0], a01 = a[1], a02 = a[2], a03 = a[3], a10 = a[4], a11 = a[5], a12 = a[6], a13 = a[7], a20 = a[8], a21 = a[9], a22 = a[10], a23 = a[11], a30 = a[12], a31 = a[13], a32 = a[14], a33 = a[15];
  float b00 = a00 * a11 - a01 * a10, b01 = a00 * a12 - a02 * a10, b02 = a00 * a13 - a03 * a10, b03 = a01 * a12 - a02 * a11, b04 = a01 * a13 - a03 * a11, b05 = a02 * a13 - a03 * a12,
    b06 = a20 * a31 - a21 * a30, b07 = a20 * a32 - a22 * a30, b08 = a20 * a33 - a23 * a30, b09 = a21 * a32 - a22 * a31, b10 = a21 * a33 - a23 * a31, b11 = a22 * a33 - a23 * a32;
  float det = b00 * b11 - b01 * b10 + b02 * b09 + b03 * b08 - b04 * b07 + b05 * b06; if (det == 0) return O; det = 1 / det;
  o[0] = (a11 * b11 - a12 * b10 + a13 * b09) * det; o[1] = (a02 * b10 - a01 * b11 - a03 * b09) * det; o[2] = (a31 * b05 - a32 * b04 + a33 * b03) * det; o[3] = (a22 * b04 - a21 * b05 - a23 * b03) * det;
  o[4] = (a12 * b08 - a10 * b11 - a13 * b07) * det; o[5] = (a00 * b11 - a02 * b08 + a03 * b07) * det; o[6] = (a32 * b02 - a30 * b05 - a33 * b01) * det; o[7] = (a20 * b05 - a22 * b02 + a23 * b01) * det;
  o[8] = (a10 * b10 - a11 * b08 + a13 * b06) * det; o[9] = (a01 * b08 - a00 * b10 - a03 * b06) * det; o[10] = (a30 * b04 - a31 * b02 + a33 * b00) * det; o[11] = (a21 * b02 - a20 * b04 - a23 * b00) * det;
  o[12] = (a11 * b07 - a10 * b09 - a12 * b06) * det; o[13] = (a00 * b09 - a01 * b07 + a02 * b06) * det; o[14] = (a31 * b01 - a30 * b03 - a32 * b00) * det; o[15] = (a20 * b03 - a21 * b01 + a22 * b00) * det;
  return O;
}
struct Basis { V3 f, r, u; };
inline Basis camBasis(double yaw, double pitch) {
  double cp = std::cos(pitch), sp = std::sin(pitch), cy = std::cos(yaw), sy = std::sin(yaw);
  Basis b; b.f = { -sy * cp, sp, -cy * cp }; b.r = { cy, 0, -sy }; b.u = cross(b.r, b.f); return b;
}
inline M4 viewMatrix(V3 e, const Basis& b) {
  M4 o; V3 s = b.r, u = b.u, f = b.f;
  float v[16] = { float(s.x), float(u.x), float(-f.x), 0, float(s.y), float(u.y), float(-f.y), 0, float(s.z), float(u.z), float(-f.z), 0,
    float(-dot(s, e)), float(-dot(u, e)), float(dot(f, e)), 1 };
  memcpy(o.m, v, sizeof v); return o;
}
