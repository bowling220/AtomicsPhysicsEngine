// The sounds of living things and of the place itself: birds, insects, frogs, leaves in the wind, dying foam, footsteps by what
// is under the foot, wood that gives way, and the echo of the land. Built like the sources in synth.h.
#pragma once
#include "synth.h"

namespace synth {

// Where you are. All 0 to 1. The game fills it in twice a second
struct Place {
  float trees = 0, treesPan = 0.5f;  // how much foliage hangs round you, and on which side most of it is
  float day = 1;  // 0 night, 1 day
  float jungle = 0, blossom = 0, desert = 0, cold = 0;
  float shore = 0;  // the sea is near
  float echo = 0;  // how much of a sound comes back
};

// ---- the echo of a place: four delays that feed each other, duller with every round (Jot, 1991)
struct Echo {
  static constexpr int LONG = 8192, AT[4] = { 2473, 3761, 5231, 7001 };
  float line[4][LONG] = {};
  Low dull[4];
  Glide much;
  int now = 0;

  // send: what the echo hears
  void add(Ear& ear, float send, float want) {
    const float m = much(want, 1);
    float v[4], sum = 0;
    for (int i = 0; i < 4; i++) {
      v[i] = dull[i](line[i][(now - AT[i]) & (LONG - 1)], cut(3200 - 500.f * i));
      sum += v[i];
    }
    const float keep = 0.52f + 0.26f * m;
    for (int i = 0; i < 4; i++) line[i][now] = send + keep * (v[i] - 0.5f * sum) + 1e-20f;
    now = (now + 1) & (LONG - 1);
    ear.l += (v[0] + 0.7f * v[2]) * m * 0.55f;
    ear.r += (v[1] + 0.7f * v[3]) * m * 0.55f;
  }
};

// ---- birds. A song is a row of notes; a note is a whistle that slides from one pitch to another, maybe with a trill, breath or
// overtones. No bird sings the same row twice in the same way
struct Birds {
  enum Kind { THRUSH, FINCH, TIT, CUCKOO, WHOOP, PARROT, GULL, OWL, LARK, KINDS };

  struct Note {
    float from, to, len, gap, trill = 0, deep = 0, rich = 0, breath = 0;
  };

  struct Singer {
    Note note[28];
    int notes = 0, at = 0;
    float t = 0, phase = 0, close = 1, pan = 0.5f, late[64] = {};
    int w = 0;
    Low air;
  } singer[5];

  float wait = 1;

  static void add(Singer& s, Note n) {
    if (s.notes < 28) s.note[s.notes++] = n;
  }

  static void compose(Singer& s, Kind kind, Random& rnd) {
    s.notes = s.at = 0;
    s.t = s.phase = 0;
    const float tune = rnd.between(0.93f, 1.07f);
    switch (kind) {
      case THRUSH: {  // slow fluted phrases, each closed by a thin twitter
        for (int p = 0, n = 2 + int(3 * rnd()); p < n; p++) {
          float f = rnd.between(1700, 2500) * tune;
          for (int k = 0, m = 2 + int(4 * rnd()); k < m; k++) {
            const float g = f * rnd.between(0.76f, 1.30f);
            add(s, { f, g, rnd.between(0.09f, 0.26f), rnd.between(0.015f, 0.05f), rnd() < 0.3f ? 26.f : 0, 0.035f, 0.10f, 0 });
            f = std::clamp(g, 1500.f, 3300.f);
          }
          add(s, { 5200 * tune, 6300 * tune, 0.05f, 0.02f, 55, 0.14f, 0, 0.1f });
          add(s, { 6100 * tune, 4600 * tune, 0.07f, rnd.between(0.5f, 1.1f), 60, 0.16f, 0, 0.1f });
        }
        break;
      }
      case FINCH: {  // a run that tumbles down faster and faster, and a flourish
        float f = 5000 * tune, gap = 0.06f;
        for (int k = 0; k < 12; k++) {
          add(s, { f, f * 0.70f, 0.045f, gap, 0, 0, 0.12f, 0 });
          f *= 0.952f;
          gap *= 0.91f;
        }
        add(s, { 2500 * tune, 4300 * tune, 0.09f, 0.02f, 0, 0, 0.15f, 0 });
        add(s, { 4100 * tune, 2300 * tune, 0.12f, 0, 40, 0.08f, 0.15f, 0 });
        break;
      }
      case TIT:  // two notes, over and over, like a small saw
        for (int k = 0, n = 4 + int(4 * rnd()); k < n; k++) {
          add(s, { 4850 * tune, 4700 * tune, 0.095f, 0.03f, 0, 0, 0.05f, 0.03f });
          add(s, { 3650 * tune, 3560 * tune, 0.115f, 0.05f, 0, 0, 0.05f, 0.03f });
        }
        break;
      case CUCKOO:
        for (int k = 0, n = 3 + int(5 * rnd()); k < n; k++) {
          add(s, { 672 * tune, 660 * tune, 0.17f, 0.14f, 0, 0, 0.09f, 0.02f });
          add(s, { 545 * tune, 528 * tune, 0.29f, 0.72f, 0, 0, 0.09f, 0.02f });
        }
        break;
      case WHOOP:  // the jungle: calls that climb
        for (int k = 0, n = 4 + int(5 * rnd()); k < n; k++) {
          const float f = (430 + 55 * k) * tune;
          add(s, { f, f * 2.1f, 0.24f, 0.16f - 0.01f * k, 0, 0, 0.35f, 0.04f });
        }
        break;
      case PARROT:
        for (int k = 0, n = 2 + int(3 * rnd()); k < n; k++)
          add(s, { rnd.between(1500, 2100) * tune, rnd.between(900, 1500) * tune, rnd.between(0.16f, 0.32f),
                   rnd.between(0.08f, 0.3f), 95, 0.30f, 0.9f, 0.35f });
        break;
      case GULL:
        add(s, { 760 * tune, 1250 * tune, 0.34f, 0.12f, 0, 0, 0.8f, 0.07f });
        for (int k = 0, n = 3 + int(5 * rnd()); k < n; k++) add(s, { 1420 * tune, 930 * tune, 0.21f, 0.10f, 0, 0, 0.8f, 0.07f });
        break;
      case OWL:
        add(s, { 372 * tune, 356 * tune, 0.62f, 1.5f, 0, 0, 0.045f, 0.05f });
        add(s, { 380 * tune, 374 * tune, 0.13f, 0.17f, 0, 0, 0.045f, 0.05f });
        add(s, { 392 * tune, 344 * tune, 1.15f, 0, 13, 0.012f, 0.045f, 0.05f });
        break;
      default:  // LARK: high over open land, hardly a breath between the notes
        for (int k = 0; k < 28; k++) {
          const float f = rnd.between(2700, 5600) * tune;
          add(s, { f, f * rnd.between(0.75f, 1.3f), rnd.between(0.03f, 0.09f), rnd.between(0.008f, 0.03f),
                   rnd() < 0.4f ? 45.f : 0, 0.07f, 0.04f, 0 });
        }
    }
  }

  // who sings here at this hour
  static Kind choose(const Place& p, Random& rnd) {
    if (p.shore > 0.5f && p.day > 0.3f && rnd() < 0.55f - 0.3f * p.trees) return GULL;
    if (p.day < 0.25f) return OWL;
    if (rnd() < p.jungle) return rnd() < 0.5f ? WHOOP : rnd() < 0.5f ? PARROT : THRUSH;
    if (p.trees < 0.15f) return LARK;
    const float u = rnd();
    return u < 0.34f ? THRUSH : u < 0.62f ? FINCH : u < 0.88f ? TIT : CUCKOO;
  }

  // returns what the echo hears of them
  float add(Ear& ear, const Place& p, const Noise& n, float loud, float storm, Random& rnd) {
    wait -= DT;
    if (wait <= 0) {
      const bool night = p.day < 0.25f;
      const float life = (night ? 0.16f * p.trees : 0.22f + 0.78f * std::max(p.trees, 0.8f * p.shore)) * (1 - 0.9f * p.desert) *
                         (1 - 0.8f * p.cold) * (1 - storm);
      wait = rnd.between(0.7f, 5.5f) / std::max(life, 0.03f);
      if (life > 0.04f && loud > 0)
        for (Singer& s : singer) {
          if (s.at < s.notes) continue;
          compose(s, choose(p, rnd), rnd);
          s.close = rnd.between(0.10f, 1);
          s.close *= s.close;
          s.pan = rnd.between(0.04f, 0.96f);
          break;
        }
    }
    float send = 0;
    for (Singer& s : singer) {
      if (s.at >= s.notes) continue;
      const Note& q = s.note[s.at];
      s.t += DT;
      float x = 0;
      if (s.t < q.len) {
        const float u = s.t / q.len, slide = u * u * (3 - 2 * u), beat = std::sin(TAU * q.trill * s.t);
        const float f = (q.from + (q.to - q.from) * slide) * (1 + q.deep * beat);
        s.phase += f * DT;
        s.phase -= std::floor(s.phase);
        const float a = TAU * s.phase, env = std::min(1.f, u * 9) * std::min(1.f, (1 - u) * 5);
        x = std::sin(a);
        if (q.rich > 0)
          x = (x + q.rich * (0.55f * std::sin(2 * a) + 0.30f * std::sin(3 * a) + 0.16f * std::sin(4 * a))) / (1 + 0.5f * q.rich);
        x = (x * (1 - q.breath) + n.band * 2 * q.breath) * env * (1 - 0.35f * q.deep * 4 * (0.5f + 0.5f * beat));
      } else if (s.t > q.len + q.gap) {
        s.t = 0;
        s.at++;
      }
      // the air swallows the high part of what is far away; the sound reaches the far ear up to 0.6 ms later
      x = s.air(x, cut(1800 + 12000 * s.close)) * (0.02f + 0.10f * s.close) * loud;
      s.late[s.w] = x;
      const int off = int((s.pan - 0.5f) * 54);
      const float l = s.late[(s.w - std::max(off, 0)) & 63], r = s.late[(s.w - std::max(-off, 0)) & 63];
      s.w = (s.w + 1) & 63;
      ear.l += l * (1.25f - s.pan);
      ear.r += r * (0.25f + s.pan);
      send += x * (1.3f - s.close);
    }
    return send;
  }
};

// ---- insects and frogs. A cricket draws a comb over its wing: three or four short pulses of one clear tone, then a rest. A
// cicada clicks a drum in its belly some hundred times a second
struct Night {
  struct Cricket {
    float f, rate, pan, close, t = 0, phase = 0;
    int pulses;
  } cricket[5] = { { 4320, 2.3f, 0.12f, 0.9f, 0, 0, 3 },
                   { 4710, 2.7f, 0.83f, 0.6f, 0.2f, 0, 4 },
                   { 3980, 1.9f, 0.62f, 0.4f, 0.1f, 0, 3 },
                   { 5150, 3.1f, 0.30f, 0.3f, 0.3f, 0, 3 },
                   { 4450, 2.1f, 0.95f, 0.25f, 0.05f, 0, 4 } };

  struct Frog {
    float t = 9, f = 800, pan = 0.5f, phase = 0;
    int croaks = 0;
  } frog[3];

  Glide crickets, cicadas, frogs;
  Low thin, thick;
  float swell = 0, drum = 0, wait = 2;

  void add(Ear& ear, const Place& p, const Noise& n, float loud, float storm, Random& rnd) {
    const float warm = (1 - p.cold) * (1 - storm), dark = 1 - p.day,
                c = crickets(loud * warm * dark * (1 - 0.5f * p.shore), 0.6f),
                z = cicadas(loud * warm * p.day * std::max(p.jungle, 0.35f * p.desert) * std::min(1.f, 0.4f + p.trees), 0.6f),
                f = frogs(loud * warm * dark * std::max(p.jungle, 0.25f * p.trees), 0.6f);
    if (c > 0.002f)
      for (Cricket& k : cricket) {
        k.t += DT * k.rate;
        if (k.t >= 1) k.t -= 1 + 0.12f * (rnd() - 0.5f);
        const float s = k.t / k.rate / 0.031f;  // one pulse every 31 ms
        if (s < 0 || s >= k.pulses) continue;
        const float u = s - std::floor(s);
        if (u > 0.62f) continue;
        k.phase += k.f * (1 - 0.02f * u) * DT;
        k.phase -= std::floor(k.phase);
        const float e = std::sin(3.14159f * u / 0.62f);
        ear.add(std::sin(TAU * k.phase) * e * e * c * k.close * 0.030f, k.pan);
      }
    if (z > 0.002f) {
      swell += DT * 0.11f;
      swell -= std::floor(swell);
      drum += DT * 128;
      drum -= std::floor(drum);
      const float up = 0.35f + 0.65f * std::pow(std::sin(3.14159f * swell), 2.f), h = thin(n.r, cut(6900)),
                  x = h - thick(h, cut(4700));
      ear.add(x * std::exp(-drum * 5) * up * z * 0.34f, 0.35f + 0.3f * swell);
    }
    if (f > 0.002f) {
      wait -= DT;
      if (wait <= 0) {
        wait = rnd.between(0.4f, 3.2f);
        for (Frog& q : frog)
          if (q.croaks <= 0) {
            q = { 0, rnd.between(520, 1150), rnd.between(0.1f, 0.9f), 0, 1 + int(4 * rnd()) };
            break;
          }
      }
      for (Frog& q : frog) {
        if (q.croaks <= 0) continue;
        q.t += DT;
        if (q.t > 0.42f) {
          q.t = 0;
          q.croaks--;
        }
        if (q.t > 0.21f) continue;
        q.phase += q.f * (1 + 0.5f * q.t) * DT;
        q.phase -= std::floor(q.phase);
        const float u = q.t * 47, beat = u - std::floor(u);  // the throat opens 47 times a second
        ear.add(std::sin(TAU * q.phase) * std::exp(-beat * 4) * std::sin(3.14159f * q.t / 0.21f) * f * 0.05f, q.pan);
      }
    }
  }
};

// ---- leaves: thousands of small dry touches that come and go with the gusts. Needles hiss higher and steadier
struct Leaves {
  Glide level;

  struct Side {
    float gust = 0, to = 0, left = 0, touch = 0;
    Low a, b;
  } side[2];

  void add(Ear& ear, const Noise& n, float want, float pan, float needles, Random& rnd) {
    const float w = level(want, 0.7f);
    if (w < 0.003f) return;
    for (int s = 0; s < 2; s++) {
      Side& e = side[s];
      e.left -= DT;
      if (e.left <= 0) {
        e.left = rnd.between(0.5f, 2.6f);
        e.to = rnd() * rnd();
      }
      e.gust += (e.to - e.gust) * DT * 1.6f;
      const float k = w * (0.25f + 1.9f * e.gust);
      if (rnd() < (300 + 2600 * k) * DT) e.touch += rnd() * 0.8f;
      e.touch *= 1 - DT * 420;
      const float x = e.a(s ? n.r : n.l, cut(4200 + 3000 * needles)), y = x - e.b(x, cut(1100 + 1500 * needles));
      (s ? ear.r : ear.l) += y * k * (0.22f + (1 - 0.6f * needles) * e.touch) * 0.55f * (s ? 0.5f + pan : 1.5f - pan);
    }
  }
};

// ---- foam that dies on the sand: each bursting bubble is one tiny click
struct Fizz {
  Glide level[2];
  float click[2] = {};

  void add(Ear& ear, const Noise& n, float left, float right, Random& rnd) {
    for (int s = 0; s < 2; s++) {
      const float w = level[s](s ? right : left, 4);
      if (w < 0.003f) continue;
      if (rnd() < 5200 * w * DT) click[s] += rnd() * rnd();
      click[s] *= 1 - DT * 2600;
      const float h = s ? n.highR : n.highL;
      (s ? ear.r : ear.l) += h * (0.030f * w + 0.16f * click[s] * std::sqrt(w));
    }
  }
};

// ---- footsteps. A step is a dull thump of the heel, then the grains that give way while the weight rolls to the toes: how many,
// how loud and how they ring depends on the ground (Cook, 1997)
struct Steps {
  enum On { SAND, EARTH, GRASS, GRAVEL, SNOW, ROCK, WOOD, ICE, KINDS };

  struct Sort {
    float thump, thumpHz, grains, grainHz, spread, ring, loud, len;  // ring: how long one grain sounds, in seconds
  };

  static constexpr Sort SORT[KINDS] = {
    { 0.30f, 85, 2600, 1500, 0.8f, 0.0006f, 0.36f, 0.20f }, { 0.62f, 78, 700, 900, 0.7f, 0.0011f, 0.34f, 0.15f },
    { 0.40f, 72, 1500, 3000, 0.7f, 0.0008f, 0.26f, 0.23f }, { 0.36f, 95, 420, 2700, 1.1f, 0.0022f, 0.85f, 0.20f },
    { 0.26f, 62, 1900, 1150, 0.5f, 0.0016f, 0.70f, 0.30f }, { 0.70f, 160, 120, 2300, 0.9f, 0.0012f, 0.45f, 0.07f },
    { 0.95f, 135, 90, 700, 0.8f, 0.0040f, 0.40f, 0.09f },   { 0.60f, 190, 260, 3600, 0.9f, 0.0020f, 0.40f, 0.10f }
  };

  struct Grain {
    float x = 0, y = 0, cx = 1, cy = 0;
  } grain[24];

  Sort now = SORT[SAND];
  float power = 0, t = 9, pan = 0.5f, phase = 0;
  int next = 0;

  void step(float e, On on, bool left) {
    now = SORT[on];
    power = e;
    pan = left ? 0.42f : 0.58f;
    t = phase = 0;
  }

  // returns what the echo hears
  float add(Ear& ear, Random& rnd) {
    if (t > 0.8f) return 0;
    t += DT;
    float x = 0;
    if (t < 0.12f) {
      phase += now.thumpHz * (1 + 0.7f * std::exp(-t * 70)) * DT;
      x += std::sin(TAU * phase) * now.thump * std::exp(-t * 38) * std::min(1.f, t * 500) * power;
    }
    // heel, then toes
    const float u = t / now.len,
                roll = std::exp(-std::pow((u - 0.16f) / 0.13f, 2.f)) + 0.75f * std::exp(-std::pow((u - 0.72f) / 0.22f, 2.f));
    if (rnd() < now.grains * roll * DT) {
      Grain& g = grain[next];
      next = (next + 1) % 24;
      const float f = now.grainHz * std::exp(now.spread * (rnd() - 0.5f) * 1.6f),
                  decay = std::exp(-DT / (now.ring * rnd.between(0.6f, 1.6f)));
      g = { 0, (0.15f + rnd() * rnd()) * now.loud * power * 0.55f, std::cos(TAU * f * DT) * decay,
            std::sin(TAU * f * DT) * decay };
    }
    for (Grain& g : grain) {
      const float a = g.x * g.cx - g.y * g.cy;
      g.y = g.x * g.cy + g.y * g.cx;
      g.x = a;
      x += a;
    }
    ear.add(x * 1.4f, pan);
    return x * 0.25f;
  }
};

// ---- a trunk that gives way: the fibres stick and slip, faster and faster, and each slip rings in the wood
struct Creak {
  float power = 0, t = 0, slip = 0, load = 0, x[3] = {}, v[3] = {};

  void start(float e) {
    power = std::max(power, e);
    t = 0;
  }

  float add(Ear& ear, const Noise& n, Random& rnd) {
    if (power <= 0) return 0;
    t += DT;
    if (t > 2.2f) {
      power = 0;
      return 0;
    }
    load += DT * (14 + 60 * t * t) * (0.7f + 0.6f * rnd());
    float hit = 0;
    if (load > 1) {
      load = 0;
      hit = rnd.between(0.35f, 1) * std::min(1.f, 0.35f + t * 0.5f);
      slip = 1;
    }
    slip *= 1 - DT * 260;
    const float hz[3] = { 310, 840, 1730 };
    float s = 0;
    for (int k = 0; k < 3; k++) {  // three modes of the trunk
      const float w = TAU * hz[k] * DT;
      v[k] += (-w * x[k] - (0.012f + 0.010f * k) * v[k]) + hit * (0.5f - 0.13f * k);
      x[k] += w * v[k];
      s += x[k];
    }
    const float out = (s * 0.16f + n.band * slip * 0.25f) * power * std::min(1.f, (2.2f - t) * 4);
    ear.add(out, 0.5f);
    return out * 0.5f;
  }
};

}  // namespace synth
