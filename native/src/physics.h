// AtomicsVoxelEngine native — CPU rigid bodies on 2 cm particle clouds (port of the web solver).
// Narrow phase runs on all hardware threads (per body vs room, per pair vs SDF); the sequential-impulse
// solve stays serial (Gauss-Seidel). Same algorithm: manifold reduction, warm starting, anchored friction,
// split impulse, shock propagation, sleeping, speculative contacts, PD grab drive.
#pragma once
#include "mathx.h"
#include "voxelgrid.h"
#include "jobs.h"
#include "scale.h"
#include <memory>
#include <functional>
#include <array>
#include <unordered_set>
#include <map>
#include <string>
#include <chrono>


struct BodyShape {                       // immutable, shared by every copy of a prop
  std::string name;
  std::unique_ptr<VoxelGrid> grid;       // 1 cm render grid
  int origin[3], dims[3];
  V3 com;                                // metres in voxel frame
  double mass, invMass; M3 Il, invIl;
  std::vector<float> particles;          // rel. COM
  std::string particleMode; int massCells;
  V3 lmin, lmax;
  std::vector<float> sdf; int sd[3]; int pad;
  float friction, restitution;
  std::vector<struct GpuMesh*> meshes; std::vector<std::array<int, 3>> meshOff;
  // triangle-mesh props (props.h): render meshes in units of VS*meshS; mesh metres + meshLocal = body local (rel. COM)
  double meshS = 1; V3 meshLocal, meshC; double meshR = 0; bool triMesh = false; int flags = 0, propIndex = -1; double volume = 0;
};

struct RigidBody {
  std::shared_ptr<BodyShape> s;
  int id = -1;
  V3 pos, v, w, vp, wp; Q q; M3 R, invIw;
  double aabb[6];
  bool sleeping = false, held = false; double sleepT = 0, restLift = -1; int level = 0;
  float friction, restitution, grabStiffness = 1;
  std::string tag;
  double fuse = -1, armT = 0; V3 lastV;   // explosives: fuse seconds left (-1 = unlit), time until impact triggers arm
  std::vector<float> wpos; uint64_t wposStep = ~0ull; uint64_t rrStep = ~0ull;
  explicit RigidBody(std::shared_ptr<BodyShape> sh) : s(sh), friction(sh->friction), restitution(sh->restitution) { wpos.resize(sh->particles.size()); }
  void updateDerived() {
    R = qmat(q); invIw = RART(R, s->invIl);
    V3 c = (s->lmin + s->lmax) * 0.5, e = (s->lmax - s->lmin) * 0.5;
    double cc[3] = { c.x, c.y, c.z }, ee[3] = { e.x, e.y, e.z }, p[3] = { pos.x, pos.y, pos.z };
    for (int r = 0; r < 3; r++) {
      double ce = p[r] + R[r * 3] * cc[0] + R[r * 3 + 1] * cc[1] + R[r * 3 + 2] * cc[2];
      double ex = std::fabs(R[r * 3]) * ee[0] + std::fabs(R[r * 3 + 1]) * ee[1] + std::fabs(R[r * 3 + 2]) * ee[2];
      aabb[r] = ce - ex; aabb[r + 3] = ce + ex;
    }
  }
  V3 toWorld(V3 l) const { return pos + mul(R, l); }
  V3 toLocal(V3 w) const { return tmul(R, w - pos); }
};

struct Contact {
  int a, b; V3 p, n; double d, mu, e;
  V3 ra, rb, t1, t2; double kn, kt1, kt2, target, bias, jn = 0, jt1 = 0, jt2 = 0, jp = 0, fb1 = 0, fb2 = 0; int lvl = 0;
  V3 lp, aA, aB;
};
struct CPt { V3 p, n; double d; };

inline int bucketOf(V3 n) {
  double ax = std::fabs(n.x), ay = std::fabs(n.y), az = std::fabs(n.z);
  if (ax >= ay && ax >= az) return n.x > 0 ? 0 : 1; if (ay >= az) return n.y > 0 ? 2 : 3; return n.z > 0 ? 4 : 5;
}
inline void reduce4(std::vector<CPt>& pts, std::vector<CPt>& out) {
  size_t n = pts.size(); if (n <= 4) { out.insert(out.end(), pts.begin(), pts.end()); return; }
  size_t ia = 0; V3 g; double dmax = -1e9, dmin = 1e9;
  for (size_t i = 0; i < n; i++) { g = g + pts[i].p; if (pts[i].d > dmax) { dmax = pts[i].d; ia = i; } dmin = std::min(dmin, pts[i].d); }
  if (dmax - dmin < 0.1 * PS) { g = g * (1.0 / n); double bd = -1; for (size_t i = 0; i < n; i++) { V3 q = pts[i].p - g; double d2 = dot(q, q); if (d2 > bd + 1e-12) { bd = d2; ia = i; } } }
  CPt A = pts[ia]; size_t ib = 0; double best = -1;
  for (size_t i = 0; i < n; i++) { V3 q = pts[i].p - A.p; double d2 = dot(q, q); if (d2 > best) { best = d2; ib = i; } }
  CPt B = pts[ib]; size_t ic = 0; best = -1;
  for (size_t i = 0; i < n; i++) { V3 c = cross(B.p - A.p, pts[i].p - A.p); double a2 = dot(c, c); if (a2 > best) { best = a2; ic = i; } }
  CPt C = pts[ic];
  auto area = [](V3 P, V3 Qp, V3 S) { return len(cross(Qp - P, S - P)); };
  long id = -1; best = -1;
  for (size_t i = 0; i < n; i++) { if (i == ia || i == ib || i == ic) continue; double s = area(A.p, B.p, pts[i].p) + area(B.p, C.p, pts[i].p) + area(C.p, A.p, pts[i].p); if (s > best) { best = s; id = (long)i; } }
  out.push_back(A); out.push_back(B); out.push_back(C); if (id >= 0) out.push_back(pts[id]);
}

// water acting on one body: lift and drag summed over its submerged particles. Drag is solved implicitly, so it cannot
// overshoot however light the body is. World::step adds gravity before it moves a body, so the solve includes gravity:
// otherwise a strongly damped body creeps down by g*dt every step however large its lift.
struct WaterForces {
  V3 F, T; double C = 0, Cr = 0, lift = 0, share, area;   // share: volume per particle; area: frontal area per particle
  WaterForces(const RigidBody* b, size_t np) : share(b->s->volume / np), area(std::pow(b->s->volume, 2.0 / 3) / np) {}
  // f: submerged part of the particle; lin: drag rate (1/s) on the water it displaces; quad: 1/2 * drag coefficient
  void add(V3 r, V3 vel, double f, double rho, double lin, double quad) {
    double up = rho * 9.81 * share * f, c = rho * f * (lin * share + quad * area * len(vel));
    V3 q = v3(0, up, 0) - vel * c; F = F + q; T = T + cross(r, q); C += c; Cr += c * dot(r, r); lift += up;
  }
  // a sleeping body stays asleep while its lift is what it was when it came to rest
  bool staysAsleep(RigidBody* b) const {
    double W = b->s->mass * 9.81; if (!b->sleeping) { b->restLift = -1; return false; }
    if (b->restLift < 0) b->restLift = lift;
    return std::fabs(lift - b->restLift) < 0.05 * W && lift < 1.05 * W;
  }
  void apply(RigidBody* b, double dt, double step) const {
    double im = b->s->invMass, ii = std::max({ b->invIw[0], b->invIw[4], b->invIw[8] }), a = C * dt * im, g = 9.81;
    V3 dv = (F * (dt * im) + v3(0, a * g * (dt + step) * 0.5, 0)) * (1 / (1 + a)); double dl = len(dv); if (dl > 2) dv = dv * (2 / dl);
    b->v = b->v + dv; b->w = b->w + mul(b->invIw, T * (dt / (1 + Cr * dt * ii)));
  }
};

struct World {
  VoxelGrid* grid;
  std::vector<std::unique_ptr<RigidBody>> bodies;
  std::vector<Contact> contacts;
  double dt = 1.0 / 120, gravity = -9.81, maxExtent = 0.5;
  int iterations = 10, posIterations = 4, shockPasses = 2;
  bool allowSleep = true;
  uint64_t stepCount = 0;
  struct Held { RigidBody* body = nullptr; V3 lp, target, camVel; double dist = 1.2; Q relQ, camYawQ; bool hasTarget = false; } held;
  RigidBody* selected = nullptr;
  struct Warm { V3 l, aA, aB, f; double jn; };
  std::map<uint64_t, std::vector<Warm>> warm;
  struct Stats { int contacts = 0, pairs = 0, awake = 0; double stepMs = 0, narrowMs = 0, solveMs = 0; } stats;
  double SLOP = 0.001, BETA = 0.3;   // SLOP is rescaled with VS in step()

  // a static world made of meshes instead of voxels (the sandbox): signed distance in metres, normal when asked
  std::function<double(double, double, double, V3*)> meshSDF;
  explicit World(VoxelGrid* g) : grid(g) {}
  RigidBody* add(std::unique_ptr<RigidBody> b) {
    b->id = (int)bodies.size(); b->updateDerived();
    maxExtent = std::max({ maxExtent, b->aabb[3] - b->aabb[0], b->aabb[4] - b->aabb[1], b->aabb[5] - b->aabb[2] });
    bodies.push_back(std::move(b)); return bodies.back().get();
  }
  void removeBody(RigidBody* b) {
    if (held.body == b) held.body = nullptr; if (selected == b) selected = nullptr;
    for (size_t i = 0; i < bodies.size(); i++) if (bodies[i].get() == b) { bodies.erase(bodies.begin() + i); break; }
    for (size_t i = 0; i < bodies.size(); i++) { bodies[i]->id = (int)i; wake(bodies[i].get()); }
    warm.clear();
  }
  void clear() { bodies.clear(); contacts.clear(); warm.clear(); held = {}; selected = nullptr; maxExtent = 0.5; }
  void wake(RigidBody* b) { b->sleeping = false; b->sleepT = 0; }

  const float* worldParticles(RigidBody* b) {
    if (b->wposStep == stepCount) return b->wpos.data();
    const auto& P = b->s->particles; const M3& R = b->R;
    for (size_t i = 0; i < P.size(); i += 3) {
      double x = P[i], y = P[i + 1], z = P[i + 2];
      b->wpos[i] = float(b->pos.x + R[0] * x + R[1] * y + R[2] * z); b->wpos[i + 1] = float(b->pos.y + R[3] * x + R[4] * y + R[5] * z); b->wpos[i + 2] = float(b->pos.z + R[6] * x + R[7] * y + R[8] * z);
    }
    b->wposStep = stepCount; return b->wpos.data();
  }

  double fieldContact(double px, double py, double pz, V3& out, double margin) const {
    const VoxelGrid& g = *grid; double s = PS, r = PR + margin;
    int x0 = (int)std::floor((px - r) / s), x1 = (int)std::floor((px + r) / s), y0 = (int)std::floor((py - r) / s), y1 = (int)std::floor((py + r) / s), z0 = (int)std::floor((pz - r) / s), z1 = (int)std::floor((pz + r) / s);
    double best = -1e9, reach2 = r * r;   // cells further than r cannot make a contact; the limit shrinks as contacts are found
    for (int z = z0; z <= z1; z++) for (int y = y0; y <= y1; y++) {
     double ry = py - std::clamp(py, y * s, y * s + s), rz = pz - std::clamp(pz, z * s, z * s + s); if (ry * ry + rz * rz > reach2) continue;
     for (uint32_t row = g.occ2Row(x0, x1 - x0 + 1, y, z); row; row &= row - 1) {
      unsigned long bit; _BitScanForward(&bit, row); int x = x0 + (int)bit;
      double mnx = x * s, mny = y * s, mnz = z * s, mxx = mnx + s, mxy = mny + s, mxz = mnz + s;
      double qx = std::clamp(px, mnx, mxx), qy = std::clamp(py, mny, mxy), qz = std::clamp(pz, mnz, mxz);
      double dx = px - qx, dy = py - qy, dz = pz - qz, d2 = dx * dx + dy * dy + dz * dz;
      if (d2 > 1e-14) { double d = std::sqrt(d2), depth = PR - d; if (depth > best) { best = depth; out = { dx / d, dy / d, dz / d }; if (d < r) reach2 = std::min(reach2, d2 * 1.000001); } }
      else {
        static const int off[6][3] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
        double fd[6] = { mxx - px, px - mnx, mxy - py, py - mny, mxz - pz, pz - mnz }, bd = 1e9; int bn = -1;
        for (int f = 0; f < 6; f++) for (int k = 1; k <= 8; k++) {
          if (!g.isOcc2(x + off[f][0] * k, y + off[f][1] * k, z + off[f][2] * k)) { double dist = fd[f] + (k - 1) * s; if (dist < bd) { bd = dist; bn = f; } break; }
          if (fd[f] + k * s > bd) break;
        }
        if (bn >= 0 && PR + bd > best) { best = PR + bd; out = { (double)off[bn][0], (double)off[bn][1], (double)off[bn][2] }; }
      }
     }
    }
    return best;
  }

  void emit(std::vector<CPt>* B, int a, int b, double mu, double e, std::vector<Contact>& outC) {
    std::vector<CPt> F, tmp;
    for (int k = 0; k < 6; k++) {
      auto& L = B[k]; if (L.empty()) continue;
      double dmax = -1e9; for (auto& p : L) dmax = std::max(dmax, p.d);
      F.clear(); for (auto& p : L) if (p.d >= dmax - 0.6 * PS) F.push_back(p);
      V3 m; for (auto& p : F) m = m + p.n * std::max(p.d - dmax + 0.65 * PS, 1e-4);
      double ml = len(m); if (ml < 1e-12) ml = 1; m = m * (1 / ml);
      tmp.clear(); reduce4(F, tmp);
      for (auto& p : tmp) { Contact c{}; c.a = a; c.b = b; c.p = p.p; c.n = m; c.d = p.d; c.mu = mu; c.e = e; outC.push_back(c); }
      L.clear();
    }
  }

  void staticContacts(RigidBody* b, std::vector<Contact>& out) {
    const double* a = b->aabb; double ext = std::max({ a[3] - a[0], a[4] - a[1], a[5] - a[2] }) * 0.5;
    double spd = len(b->v) + len(b->w) * ext, margin = std::min(5 * PS, MARGIN + spd * dt * 1.25), m = PR + margin;
    const double iv = 1.0 / VS;
    if (meshSDF) {
      V3 c = v3((a[0] + a[3]) / 2, (a[1] + a[4]) / 2, (a[2] + a[5]) / 2); double hd = 0.5 * std::sqrt((a[3] - a[0]) * (a[3] - a[0]) + (a[4] - a[1]) * (a[4] - a[1]) + (a[5] - a[2]) * (a[5] - a[2]));
      if (meshSDF(c.x, c.y, c.z, nullptr) > hd + m) return;
      const float* W = b->wpos.data(); size_t n = b->wpos.size(); std::vector<CPt> B[6];
      for (size_t i = 0; i < n; i += 3) {
        double sd = meshSDF(W[i], W[i + 1], W[i + 2], nullptr); if (sd > m) continue;
        V3 nrm; sd = meshSDF(W[i], W[i + 1], W[i + 2], &nrm); double d = PR - sd; if (d <= -margin) continue;
        B[bucketOf(nrm)].push_back({ v3(W[i], W[i + 1], W[i + 2]) - nrm * PR, nrm, d });
      }
      emit(B, b->id, -1, std::sqrt(b->friction * 0.6), std::max<double>(b->restitution, 0.2) * 0.8, out);
      return;
    }
    if (!grid->anyNonEmptyBox((int)std::floor((a[0] - m) * iv), (int)std::floor((a[1] - m) * iv), (int)std::floor((a[2] - m) * iv), (int)std::floor((a[3] + m) * iv), (int)std::floor((a[4] + m) * iv), (int)std::floor((a[5] + m) * iv))) return;
    const float* W = b->wpos.data(); size_t n = b->wpos.size();
    std::vector<CPt> B[6]; V3 nrm;
    for (size_t i = 0; i < n; i += 3) {
      double px = W[i], py = W[i + 1], pz = W[i + 2], vx = px * iv, vy = py * iv, vz = pz * iv;
      int cx = (int)std::floor(vx / 32), cy = (int)std::floor(vy / 32), cz = (int)std::floor(vz / 32);
      if (grid->chunkState(cx, cy, cz) == EMPTY) {
        double fx = vx - cx * 32, fy = vy - cy * 32, fz = vz - cz * 32, mm = m * iv + 0.5;
        if (fx > mm && fx < 32 - mm && fy > mm && fy < 32 - mm && fz > mm && fz < 32 - mm) continue;
      }
      double d = fieldContact(px, py, pz, nrm, margin);
      if (d <= -margin) continue;
      B[bucketOf(nrm)].push_back({ v3(px, py, pz) - nrm * PR, nrm, d });
    }
    emit(B, b->id, -1, std::sqrt(b->friction * 0.6), std::max<double>(b->restitution, 0.2) * 0.8, out);
  }

  double sdfSample(const RigidBody* B, double lx, double ly, double lz, V3* g) const {
    const BodyShape& S = *B->s; int sx = S.sd[0], sy = S.sd[1], sz = S.sd[2];
    double u = (lx + S.com.x) / PS - 0.5 + S.pad, v = (ly + S.com.y) / PS - 0.5 + S.pad, w = (lz + S.com.z) / PS - 0.5 + S.pad;
    if (u < 0 || v < 0 || w < 0 || u >= sx - 1 || v >= sy - 1 || w >= sz - 1) return 1e9;
    int i = (int)u, j = (int)v, k = (int)w; double fu = u - i, fv = v - j, fw = w - k; int sxy = sx * sy, idx = i + sx * (j + sy * k);
    const float* D = S.sdf.data();
    double c0 = D[idx], c1 = D[idx + 1], c2 = D[idx + sx], c3 = D[idx + sx + 1], c4 = D[idx + sxy], c5 = D[idx + sxy + 1], c6 = D[idx + sxy + sx], c7 = D[idx + sxy + sx + 1];
    double x00 = c0 + (c1 - c0) * fu, x10 = c2 + (c3 - c2) * fu, x01 = c4 + (c5 - c4) * fu, x11 = c6 + (c7 - c6) * fu, y0 = x00 + (x10 - x00) * fv, y1 = x01 + (x11 - x01) * fv;
    if (g) {
      g->x = (1 - fv) * (1 - fw) * (c1 - c0) + fv * (1 - fw) * (c3 - c2) + (1 - fv) * fw * (c5 - c4) + fv * fw * (c7 - c6);
      g->y = (1 - fu) * (1 - fw) * (c2 - c0) + fu * (1 - fw) * (c3 - c1) + (1 - fu) * fw * (c6 - c4) + fu * fw * (c7 - c5);
      g->z = (1 - fu) * (1 - fv) * (c4 - c0) + fu * (1 - fv) * (c5 - c1) + (1 - fu) * fv * (c6 - c2) + fu * fv * (c7 - c3);
    }
    return y0 + (y1 - y0) * fw;
  }
  void oneWay(RigidBody* A, RigidBody* Bd, std::vector<Contact>& out) {
    const double *aa = A->aabb, *ba = Bd->aabb; double m = PR + MARGIN;
    double x0 = std::max(aa[0], ba[0]) - m, y0 = std::max(aa[1], ba[1]) - m, z0 = std::max(aa[2], ba[2]) - m, x1 = std::min(aa[3], ba[3]) + m, y1 = std::min(aa[4], ba[4]) + m, z1 = std::min(aa[5], ba[5]) + m;
    if (x0 > x1 || y0 > y1 || z0 > z1) return;
    const float* W = A->wpos.data(); size_t n = A->wpos.size(); const M3& R = Bd->R;
    std::vector<CPt> BK[6]; V3 g;
    for (size_t i = 0; i < n; i += 3) {
      double px = W[i], py = W[i + 1], pz = W[i + 2];
      if (px < x0 || px > x1 || py < y0 || py > y1 || pz < z0 || pz > z1) continue;
      V3 l = tmul(R, v3(px, py, pz) - Bd->pos);
      double d = sdfSample(Bd, l.x, l.y, l.z, &g); if (d >= m) continue;
      V3 nw = mul(R, g); double nl = len(nw); if (nl < 1e-9) continue; nw = nw * (1 / nl);
      BK[bucketOf(nw)].push_back({ v3(px, py, pz) - nw * PR, nw, PR - d });
    }
    emit(BK, A->id, Bd->id, std::sqrt(A->friction * Bd->friction), std::max(A->restitution, Bd->restitution), out);
  }

  std::vector<std::pair<RigidBody*, RigidBody*>> broadphase() {
    std::vector<std::pair<RigidBody*, RigidBody*>> pairs; double cell = maxExtent;
    std::unordered_map<int64_t, std::vector<RigidBody*>> map; std::unordered_set<int64_t> seen;
    for (auto& up : bodies) {
      RigidBody* b = up.get(); const double* a = b->aabb;
      int xa = (int)std::floor(a[0] / cell), xb = (int)std::floor(a[3] / cell), ya = (int)std::floor(a[1] / cell), yb = (int)std::floor(a[4] / cell), za = (int)std::floor(a[2] / cell), zb = (int)std::floor(a[5] / cell);
      for (int z = za; z <= zb; z++) for (int y = ya; y <= yb; y++) for (int x = xa; x <= xb; x++) {
        int64_t key = ((int64_t)(x + 512) * 1024 + (y + 512)) * 1024 + (z + 512);
        auto& L = map[key];
        for (RigidBody* o : L) {
          if (o->sleeping && b->sleeping) continue;
          int64_t pk = o->id < b->id ? (int64_t)o->id * 65536 + b->id : (int64_t)b->id * 65536 + o->id;
          if (!seen.insert(pk).second) continue;
          const double* p = o->aabb; double mm = 2 * (PR + MARGIN);
          if (p[0] > a[3] + mm || p[3] < a[0] - mm || p[1] > a[4] + mm || p[4] < a[1] - mm || p[2] > a[5] + mm || p[5] < a[2] - mm) continue;
          pairs.push_back({ o, b });
        }
        L.push_back(b);
      }
    }
    return pairs;
  }

  void holdDrive() {
    if (!held.body || !held.hasTarget) return;
    RigidBody* b = held.body; wake(b);
    V3 P = b->toWorld(held.lp);
    double k = 14 * b->grabStiffness; V3 v = (held.target - P) * k + held.camVel;
    double vl = len(v); if (vl > 6) v = v * (6 / vl);
    V3 dv = v - b->v; double maxDv = 90 * b->grabStiffness * dt, dl = len(dv); if (dl > maxDv) dv = dv * (maxDv / dl);
    b->v = b->v + dv;
    Q qT = qmul(held.camYawQ, held.relQ), qe = qmul(qT, qconj(b->q));
    if (qe.w < 0) qe = { -qe.x, -qe.y, -qe.z, -qe.w };
    double sn = std::sqrt(qe.x * qe.x + qe.y * qe.y + qe.z * qe.z); V3 wd;
    if (sn > 1e-6) { double ang = 2 * std::atan2(sn, qe.w), s = ang * 10 / sn; wd = { qe.x * s, qe.y * s, qe.z * s }; }
    V3 e = wd - b->w; double maxDw = 120 * dt, el = len(e); if (el > maxDw) e = e * (maxDw / el);
    b->w = b->w + e;
  }

  void step() {
    auto t0 = std::chrono::high_resolution_clock::now();
    stepCount++; SLOP = 0.1 * VS;
    for (auto& up : bodies) {
      RigidBody* b = up.get(); if (b->sleeping) continue;
      b->v.y += gravity * dt; double ld = 1 - 0.02 * dt, ad = 1 - 0.15 * dt; b->v = b->v * ld; b->w = b->w * ad;
    }
    holdDrive();
    for (auto& up : bodies) if (!up->sleeping) up->updateDerived();
    for (auto& up : bodies) worldParticles(up.get());   // serial: cached per step, then read-only in threads

    // ---- narrow phase on every hardware thread
    auto pairs = broadphase(); stats.pairs = (int)pairs.size();
    int nb = (int)bodies.size(), np = (int)pairs.size();
    std::vector<std::vector<Contact>> perTask(nb + np);
    jobs().parallel_for(nb + np, [&](int i, int) {
      if (i < nb) { RigidBody* b = bodies[i].get(); if (!b->sleeping) staticContacts(b, perTask[i]); }
      else { auto& pr = pairs[i - nb]; oneWay(pr.first, pr.second, perTask[i]); oneWay(pr.second, pr.first, perTask[i]); }
    });
    contacts.clear();
    std::vector<RigidBody*> toWake;
    for (int i = 0; i < nb + np; i++) {
      auto& L = perTask[i]; if (L.empty()) continue;
      contacts.insert(contacts.end(), L.begin(), L.end());
      if (i >= nb) {
        auto& pr = pairs[i - nb]; RigidBody *A = pr.first, *B = pr.second;
        auto moving = [&](RigidBody* x) { return x->held || dot(x->v, x->v) > 4 * 0.06 * 0.06 || dot(x->w, x->w) > 4 * 0.15 * 0.15; };
        if (A->sleeping && !B->sleeping && moving(B)) toWake.push_back(A);
        if (B->sleeping && !A->sleeping && moving(A)) toWake.push_back(B);
      }
    }
    stats.contacts = (int)contacts.size();
    double rr = 1 - 1.2 * dt;
    for (auto& c : contacts) { RigidBody* A = bodies[c.a].get(); if (A->rrStep != stepCount) { A->rrStep = stepCount; A->w = A->w * rr; } }
    auto t1 = std::chrono::high_resolution_clock::now();
    solve();
    // ---- integrate
    int awake = 0;
    for (auto& up : bodies) {
      RigidBody* b = up.get(); if (b->sleeping) continue; awake++;
      double vl = len(b->v); if (vl > 14) b->v = b->v * (14 / vl);
      double wl = len(b->w); if (wl > 40) b->w = b->w * (40 / wl);
      b->pos = b->pos + (b->v + b->vp) * dt;
      V3 w = b->w + b->wp; const Q o = b->q; Q q = o; double h = 0.5 * dt;
      q.x += h * (w.x * o.w + w.y * o.z - w.z * o.y); q.y += h * (w.y * o.w + w.z * o.x - w.x * o.z);
      q.z += h * (w.z * o.w + w.x * o.y - w.y * o.x); q.w += h * (-w.x * o.x - w.y * o.y - w.z * o.z);
      b->q = qnorm(q); b->vp = {}; b->wp = {};
      if (b->pos.y < -3) { b->pos = { 4.16, 1.5, 4.16 }; b->v = {}; b->w = {}; }
      if (allowSleep && !b->held && dot(b->v, b->v) < 0.06 * 0.06 && dot(b->w, b->w) < 0.15 * 0.15) {
        b->sleepT += dt; if (b->sleepT > 0.5) { b->sleeping = true; b->v = {}; b->w = {}; }
      } else b->sleepT = 0;
      b->updateDerived();
    }
    for (auto* b : toWake) wake(b);
    stats.awake = awake;
    auto t2 = std::chrono::high_resolution_clock::now();
    stats.narrowMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    stats.solveMs = std::chrono::duration<double, std::milli>(t2 - t1).count();
    stats.stepMs = stats.narrowMs + stats.solveMs;
  }

  double K(const Contact& c, RigidBody* A, RigidBody* B, bool dA, bool dB, V3 n) const {
    double k = 0;
    if (dA) { V3 i = mul(A->invIw, cross(c.ra, n)); k += A->s->invMass + dot(n, cross(i, c.ra)); }
    if (dB) { V3 i = mul(B->invIw, cross(c.rb, n)); k += B->s->invMass + dot(n, cross(i, c.rb)); }
    return k > 1e-12 ? 1 / k : 0;
  }
  V3 relVel(const Contact& c, RigidBody* A, RigidBody* B, bool pseudo) const {
    V3 r = (pseudo ? A->vp : A->v) + cross(pseudo ? A->wp : A->w, c.ra);
    if (B) r = r - ((pseudo ? B->vp : B->v) + cross(pseudo ? B->wp : B->w, c.rb));
    return r;
  }
  static void apply(RigidBody* b, V3 r, V3 imp, bool pseudo) {
    (pseudo ? b->vp : b->v) = (pseudo ? b->vp : b->v) + imp * b->s->invMass;
    (pseudo ? b->wp : b->w) = (pseudo ? b->wp : b->w) + mul(b->invIw, cross(r, imp));
  }
  void solve() {
    auto& C = contacts;
    if (C.empty()) { warm.clear(); return; }
    for (auto& up : bodies) up->level = up->sleeping ? 0 : 1000000000;
    std::vector<std::vector<int>> adj(bodies.size()); std::vector<int> queue;
    for (auto& c : C) {
      if (c.b < 0) { if (bodies[c.a]->level != 0) { bodies[c.a]->level = 0; queue.push_back(c.a); } continue; }
      adj[c.a].push_back(c.b); adj[c.b].push_back(c.a);
    }
    for (auto& up : bodies) if (up->sleeping && !adj[up->id].empty()) queue.push_back(up->id);
    for (size_t qi = 0; qi < queue.size(); qi++) { RigidBody* b = bodies[queue[qi]].get(); for (int o : adj[b->id]) if (bodies[o]->level > b->level + 1) { bodies[o]->level = b->level + 1; queue.push_back(o); } }
    for (auto& c : C) {
      RigidBody* A = bodies[c.a].get(); RigidBody* B = c.b >= 0 ? bodies[c.b].get() : nullptr;
      c.lvl = std::min(A->level, B ? B->level : 0);
      bool dA = !A->sleeping, dB = B && !B->sleeping;
      c.ra = c.p - A->pos; if (B) c.rb = c.p - B->pos;
      V3 n = c.n;
      if (std::fabs(n.x) > 0.57) { double l = std::hypot(n.y, n.x); c.t1 = { n.y / l, -n.x / l, 0 }; } else { double l = std::hypot(n.z, n.y); c.t1 = { 0, n.z / l, -n.y / l }; }
      c.t2 = cross(n, c.t1);
      c.kn = K(c, A, B, dA, dB, n); c.kt1 = K(c, A, B, dA, dB, c.t1); c.kt2 = K(c, A, B, dA, dB, c.t2);
      double vn = dot(relVel(c, A, B, false), n);
      c.target = c.d >= 0 ? (vn < -1.0 ? -c.e * vn : 0) : c.d / dt;
      c.bias = c.d > SLOP ? (c.d - SLOP) * BETA / dt : 0;
    }
    std::stable_sort(C.begin(), C.end(), [](const Contact& p, const Contact& q) { return p.lvl < q.lvl; });
    std::map<uint64_t, std::vector<Warm>> next;
    for (auto& c : C) {
      RigidBody* A = bodies[c.a].get(); RigidBody* B = c.b >= 0 ? bodies[c.b].get() : nullptr;
      uint64_t key = (uint64_t)c.a * 65536 + (uint64_t)(c.b + 1);
      c.lp = A->toLocal(c.p);
      const Warm* best = nullptr;
      auto it = warm.find(key);
      if (it != warm.end()) {
        double bd = (0.75 * PS) * (0.75 * PS); for (auto& e : it->second) { V3 q = e.l - c.lp; double d2 = dot(q, q); if (d2 < bd) { bd = d2; best = &e; } }
        if (best) {
          c.jn = best->jn * 0.85; c.jt1 = dot(best->f, c.t1) * 0.85; c.jt2 = dot(best->f, c.t2) * 0.85;
          V3 imp = c.n * c.jn + c.t1 * c.jt1 + c.t2 * c.jt2;
          if (!A->sleeping) apply(A, c.ra, imp, false); if (B && !B->sleeping) apply(B, c.rb, imp * -1, false);
        }
      }
      if (best) { c.aA = best->aA; c.aB = best->aB; } else { c.aA = c.lp; c.aB = B ? B->toLocal(c.p) : c.p; }
      V3 wa = A->toWorld(c.aA), wb = B ? B->toWorld(c.aB) : c.aB, e = wa - wb;
      if (dot(e, e) > (0.3 * PS) * (0.3 * PS)) { c.aA = c.lp; c.aB = B ? B->toLocal(c.p) : c.p; c.fb1 = c.fb2 = 0; }
      else { c.fb1 = -dot(e, c.t1) * 0.3 / dt; c.fb2 = -dot(e, c.t2) * 0.3 / dt; }
    }
    for (int it = 0; it < iterations; it++) for (auto& c : C) velIter(c, false);
    for (int s = 0; s < shockPasses; s++) for (auto& c : C) velIter(c, true);
    for (int it = 0; it < posIterations; it++) for (auto& c : C) posIter(c, false);
    for (int s = 0; s < shockPasses; s++) for (auto& c : C) posIter(c, true);
    for (auto& c : C) {
      uint64_t key = (uint64_t)c.a * 65536 + (uint64_t)(c.b + 1);
      next[key].push_back({ c.lp, c.aA, c.aB, c.t1 * c.jt1 + c.t2 * c.jt2, c.jn });
    }
    warm.swap(next);
  }
  void dyn(const Contact& c, bool shock, RigidBody*& A, RigidBody*& B, bool& dA, bool& dB) {
    A = bodies[c.a].get(); B = c.b >= 0 ? bodies[c.b].get() : nullptr; dA = !A->sleeping; dB = B && !B->sleeping;
    if (shock && dA && dB) { if (A->level < B->level) dA = false; else if (B->level < A->level) dB = false; }
  }
  void velIter(Contact& c, bool shock) {
    RigidBody *A, *B; bool dA, dB; dyn(c, shock, A, B, dA, dB); if (!dA && !dB) return;
    bool frozen = shock && B && !(dA && dB);
    double kn = frozen ? K(c, A, B, dA, dB, c.n) : c.kn;
    double vn = dot(relVel(c, A, B, false), c.n), dj = (c.target - vn) * kn, old = c.jn;
    c.jn = std::max(old + dj, 0.0); dj = c.jn - old;
    if (dj != 0) { V3 imp = c.n * dj; if (dA) apply(A, c.ra, imp, false); if (dB) apply(B, c.rb, imp * -1, false); }
    double lim = c.mu * c.jn;
    for (int t = 0; t < 2; t++) {
      V3 T = t ? c.t2 : c.t1; double kt = frozen ? K(c, A, B, dA, dB, T) : (t ? c.kt2 : c.kt1);
      double vt = dot(relVel(c, A, B, false), T), d = ((t ? c.fb2 : c.fb1) - vt) * kt;
      double& acc = t ? c.jt2 : c.jt1; double nw = std::clamp(acc + d, -lim, lim); d = nw - acc; acc = nw;
      if (d != 0) { V3 imp = T * d; if (dA) apply(A, c.ra, imp, false); if (dB) apply(B, c.rb, imp * -1, false); }
    }
  }
  void posIter(Contact& c, bool shock) {
    if (c.bias <= 0) return;
    RigidBody *A, *B; bool dA, dB; dyn(c, shock, A, B, dA, dB); if (!dA && !dB) return;
    bool frozen = shock && B && !(dA && dB);
    double kn = frozen ? K(c, A, B, dA, dB, c.n) : c.kn;
    double vn = dot(relVel(c, A, B, true), c.n), dj = (c.bias - vn) * kn, old = c.jp;
    c.jp = std::max(old + dj, 0.0); dj = c.jp - old; if (dj == 0) return;
    V3 imp = c.n * dj; if (dA) apply(A, c.ra, imp, true); if (dB) apply(B, c.rb, imp * -1, true);
  }
};
