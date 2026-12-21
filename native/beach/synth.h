// The sounds of the world, each worked out sample by sample. Nothing is recorded. Every source is a small struct with the few
// numbers it has to remember and one `add`, which adds its next sample to the left and right ear. sound.h mixes them and talks to
// the sound card.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace synth {

constexpr int RATE = 44100;
constexpr float DT = 1.0f / RATE, TAU = 6.2831853f;

// pan: 0 left to 1 right
struct Ear {
  float l = 0, r = 0;

  void add(float x, float pan) {
    l += x * (1 - pan);
    r += x * pan;
  }
};

struct Random {
  uint32_t seed = 2463534242u;

  // 0 to 1
  float operator()() {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (seed >> 8) / 16777216.0f;
  }

  float noise() { return (*this)() * 2 - 1; }

  float between(float a, float b) { return a + (b - a) * (*this)(); }
};

// how far a one-pole low-pass moves in one sample
inline float cut(float hz) {
  const float x = TAU * hz * DT;
  return x / (1 + x);
}

struct Low {
  float y = 0;

  float operator()(float x, float c) { return y += (x - y) * c; }
};

struct Glide {
  float y = 0;

  float operator()(float to, float perSecond) { return y += (to - y) * DT * perSecond; }
};

// one breath of noise for all sources, so that they do not each have to make their own
struct Noise {
  float l, r, highL, highR, band;
};

// ---- things that ring when struck: rock, ice, a dull knock
struct Ringing {
  struct Tone {
    float f = 0, amp = 0, len = 1, rise = 0, phase = 0, pan = 0.5f;
  } tone[48];

  int next = 0;

  void strike(float f, float amp, float len, float rise, float pan) {
    tone[next] = { std::min(f, 9000.f), amp, len, rise, 0, pan };
    next = (next + 1) % 48;
  }

  void add(Ear& ear) {
    for (Tone& t : tone) {
      if (t.amp < 1e-4f) continue;
      t.phase += t.f * DT;
      t.phase -= std::floor(t.phase);
      t.f *= 1 + t.rise * DT;
      ear.add(std::sin(t.phase * TAU) * t.amp, t.pan);
      t.amp *= 1 - DT / t.len;
    }
  }
};

// ---- water. What one hears of it is the air it swallows: every bubble rings like a small bell, at 3.26 / radius Hz (Minnaert,
// 1933). It dies away by the heat and sound it loses, and its note rises while it nears the surface. A splash is a slap, then a
// cloud of bubbles; a stream is bubbles without end
struct Water {
  // the note is moved on every 32 samples
  static constexpr int BUBBLES = 192, EVERY = 32;

  struct Bubble {
    float x = 0, y = 0, turnX = 1, turnY = 0, f = 0, rise = 0, decay = 1, pan = 0.5f;
    bool on = false;
  } bubble[BUBBLES];

  struct Splash {
    float power = 0, t = 0, pan = 0.5f;
  } splash[6];

  int next = 0, nextSplash = 0, tick = 0;
  float drops = 0;
  Glide flow;
  Low gurgle, bedLow[2];

  static void tune(Bubble& b) {
    const float a = TAU * b.f * DT;
    b.turnX = std::cos(a) * b.decay;
    b.turnY = std::sin(a) * b.decay;
  }

  void blow(float radius, float amp, float pan, Random& rnd) {  // radius in metres
    Bubble& b = bubble[next];
    next = (next + 1) % BUBBLES;
    const float loss = 0.13f / radius + 0.0072f * std::pow(radius, -1.5f);  // per second
    b.f = std::min(3.26f / radius, 11000.f);
    b.decay = std::exp(-loss * DT);
    b.rise = rnd() < 0.35f ? 0.1f * loss * rnd() : 0;
    b.pan = pan;
    const float phase = TAU * rnd();
    b.x = amp * std::cos(phase);
    b.y = amp * std::sin(phase);
    b.on = true;
    tune(b);
  }

  // sizes: many small ones, few big ones. The big ones carry more sound
  float radius(float least, float most, Random& rnd) {
    const float u = rnd();
    return least * std::pow(most / least, u * u);
  }

  void hit(float power, float pan) {
    splash[nextSplash] = { power, 0, pan };
    nextSplash = (nextSplash + 1) % 6;
    drops = std::min(14.f, drops + power * 9);
  }

  void drip(float n) { drops = std::min(14.f, drops + n); }

  void add(Ear& ear, const Noise& n, float moving, Random& rnd) {
    // moving: how much water runs near you, 0 to 1
    const float running = flow(moving, 3);
    if (running > 0.003f) {
      if (rnd() < (60 + 900 * running) * DT) {
        const float r = radius(0.00050f, 0.0120f, rnd);
        blow(r, running * 0.095f * std::pow(r / 0.0015f, -0.20f) * rnd.between(0.3f, 1), rnd.between(0.15f, 0.85f), rnd);
      }
      // the body of the stream
      const float bed = bedLow[1](bedLow[0](n.l, cut(260)), cut(260)),
                  wander = 0.6f + 9 * std::fabs(gurgle(rnd(), cut(7)) - 0.5f);
      ear.add((n.band * 0.085f + bed * 0.75f) * running * wander, 0.5f);
    }
    for (Splash& s : splash) {
      if (s.power <= 0) continue;
      s.t += DT;
      const float slap = std::exp(-s.t / (0.010f + 0.020f * s.power)) * std::min(1.f, s.t / 0.0015f),
                  sheet = std::exp(-s.t / (0.07f + 0.13f * s.power)) * std::min(1.f, s.t / 0.02f);
      ear.add((n.band * 2.1f * slap + (n.highL * 0.28f + n.band * 0.62f) * sheet) * std::sqrt(s.power), s.pan);
      // first the big hole closes, then smaller and smaller bubbles come out of the falling water
      const float rate = 1500 * s.power * std::exp(-s.t / (0.10f + 0.20f * s.power)) * std::min(1.f, s.t / 0.02f);
      if (rnd() < rate * DT) {
        const float big = 0.0012f + 0.0160f * s.power * std::exp(-s.t / 0.16f), r = radius(0.0007f, big, rnd);
        blow(r, 0.165f * std::pow(r / 0.002f, 0.2f) * rnd.between(0.25f, 1), std::clamp(s.pan + 0.3f * (rnd() - 0.5f), 0.f, 1.f),
             rnd);
      }
      if (s.t > 1.6f) s.power = 0;
    }
    if (drops > 0) {  // single drops fall back: a tick and one clear bubble each
      if (rnd() < drops * 3 * DT) {
        blow(rnd.between(0.0009f, 0.0030f), rnd.between(0.03f, 0.09f), rnd.between(0.25f, 0.75f), rnd);
        drops -= 1;
      }
      drops = std::max(0.f, drops - DT * 4);
    }
    const bool move = ++tick % EVERY == 0;
    for (Bubble& b : bubble) {
      if (!b.on) continue;
      const float x = b.x * b.turnX - b.y * b.turnY;
      b.y = b.x * b.turnY + b.y * b.turnX;
      b.x = x;
      ear.add(x, b.pan);
      if (move) {
        if (b.x * b.x + b.y * b.y < 1e-9f) b.on = false;
        else if (b.rise > 0) {
          b.f = std::min(b.f * (1 + b.rise * DT * EVERY), 12000.f);
          tune(b);
        }
      }
    }
  }
};

// ---- breaking waves: noise whose brightness grows with the power of the break
struct Surf {
  Glide level[2];
  Low low[2][2];

  void add(Ear& ear, const Noise& n, float left, float right) {
    for (int s = 0; s < 2; s++) {
      const float a = level[s](s ? right : left, 9), c = cut(140 + 1500 * a), x = low[s][1](low[s][0](s ? n.r : n.l, c), c);
      (s ? ear.r : ear.l) += x * (1.8f + 3.0f * a) * (0.03f + a);
    }
  }
};

// ---- wind: noise through a soft band that wanders up and down with the gusts. No steady hiss in it
struct Wind {
  Glide level;

  struct Side {
    float gust = 0, to = 0, left = 0;
    Low a, b, c;
  } side[2];

  void add(Ear& ear, const Noise& n, float want, Random& rnd) {
    const float w = level(want, 0.8f);
    if (w < 0.004f) return;
    for (int s = 0; s < 2; s++) {
      Side& e = side[s];
      e.left -= DT;
      if (e.left <= 0) {
        e.left = rnd.between(0.7f, 2.9f);
        e.to = rnd();
      }
      e.gust += (e.to - e.gust) * DT * 1.1f;
      const float c = cut(110 + 420 * w * (0.4f + e.gust));
      const float x = e.b(e.a(s ? n.r : n.l, c), c), slow = e.c(x, c * 0.25f);
      (s ? ear.r : ear.l) += (x - slow) * w * (0.5f + 1.5f * e.gust) * 2.6f;
    }
  }
};

// ---- rain: a dull patter out of many small soft drops, and a low bed under it
struct Rain {
  Glide level;

  struct Side {
    float patter = 0;
    Low a, b, c;
  } side[2];

  void add(Ear& ear, const Noise& n, float want, Random& rnd) {
    const float w = level(want, 1.2f);
    if (w < 0.004f) return;
    for (int s = 0; s < 2; s++) {
      Side& e = side[s];
      if (rnd() < (40 + 500 * w) * DT) e.patter += (0.25f + rnd() * rnd()) * 0.9f;
      e.patter *= 1 - DT * 190;
      const float x = e.b(e.a(s ? n.r : n.l, cut(1500)), cut(1100)), slow = e.c(x, cut(160));
      (s ? ear.r : ear.l) += (x - slow) * w * (0.30f + 2.2f * e.patter);
    }
  }
};

// ---- ice: a sheet of it carries high notes faster than low ones, so a crack far off arrives as a tone that falls
struct IcePing {
  float power = 0, t = 0, phase = 0;

  void crack(float e) {
    power = e;
    t = phase = 0;
  }

  void add(Ear& ear) {
    if (power < 0.002f) return;
    t += DT;
    phase += (190 + 3600 / (1 + 70 * t)) * DT;
    phase -= std::floor(phase);
    power *= 1 - DT * 5.5f;
    const float a = std::sin(TAU * phase) * power * 0.22f * std::min(1.f, t * 400), sway = 0.2f * std::sin(t * 31);
    ear.l += a * (0.8f + sway);
    ear.r += a * (0.8f - sway);
  }
};

// ---- fire: a soft fluttering roar, and sap that cracks in the wood: short dry snaps, now and then a loud one
struct Fire {
  Glide level;
  Low flutter, high, low, snapLow;
  float snap = 0, snapCut = 3000, snapPan = 0.5f;

  void add(Ear& ear, const Noise& n, float want, float pan, Random& rnd) {
    const float w = level(want, 2.5f);
    if (w < 0.003f) return;
    const float f = flutter(n.l, cut(9)), h = high(n.r, cut(420));
    ear.add((h - low(h, cut(90))) * (0.6f + 14 * std::fabs(f)) * 1.54f * w, pan);
    if (rnd() < (5 + 26 * w) * DT) {
      snap = std::max(snap, (rnd() < 0.12f ? 0.9f : rnd.between(0.12f, 0.42f)) * std::sqrt(w));
      snapCut = rnd.between(1800, 7000);
      snapPan = std::clamp(pan + 0.3f * (rnd() - 0.5f), 0.f, 1.f);
    }
    snap *= 1 - DT * 420;
    ear.add((snapLow(n.r, cut(snapCut)) - h) * snap * 1.5f, snapPan);
  }
};

// ---- thunder: a crack if it is near, then claps that roll on, each from another part of the stroke
struct Thunder {
  float power = 0, t = 0, clap[6] = {};
  Low a, b;

  void strike(float e, Random& rnd) {
    power = e;
    t = 0;
    for (float& c : clap) c = rnd();
  }

  void add(Ear& ear, const Noise& n) {
    if (power <= 0) return;
    t += DT;
    float e = 0;
    for (int k = 0; k < 6; k++) {
      const float s = k ? t - clap[k] * (1.2f + 2.4f * (1 - power)) : t;
      if (s > 0) e += std::min(1.f, s * 25) * std::exp(-s * (1.1f + 0.8f * clap[(k + 1) % 6])) * (k ? 0.45f : 0.8f);
    }
    const float c = cut(60 + 260 * power * std::exp(-t * 1.4f)),
                x = b(a(n.l, c), c) * e * power * 9 + n.band * power * power * 1.6f * std::exp(-t * 14);
    ear.l += x;
    ear.r += x * 0.9f;
    if (t > 12) power = 0;
  }
};

// ---- knocks, digging and footsteps: short shaped noise
struct Ground {
  float burst = 0, rubble = 0, foot = 0, footT = 0;
  bool footWet = false;
  Low grit;
  Glide digging;

  void step(float e, bool wet) {
    foot = e;
    footWet = wet;
    footT = 0;
  }

  void knock(float e) { burst = std::max(burst, e); }

  void debris(float e) { rubble = std::min(1.2f, rubble + e); }  // what comes down after an explosion

  void add(Ear& ear, const Noise& n, float dig, Random& rnd) {
    const float g = grit(rnd(), cut(60));
    burst *= 1 - DT * 45;
    rubble *= 1 - DT * 5;
    float x = n.band * (1.2f * burst + 1.6f * rubble) + n.highR * 0.5f * digging(dig, 9) * g;
    if (foot > 0) {
      footT += DT;
      const float e = std::min(footT / 0.012f, 1.f) * std::exp(-std::max(0.f, footT - 0.012f) / (footWet ? 0.07f : 0.045f));
      x += (footWet ? n.band * 1.1f : n.band * 0.5f + n.highL * 0.25f * (g + 0.5f)) * foot * e;
      if (footT > 0.5f) foot = 0;
    }
    ear.l += x;
    ear.r += x;
  }
};

// ---- your ears under water: only the low part gets through
struct Under {
  Glide level;
  Low a[2], b[2];

  void change(Ear& ear, float want) {
    const float u = level(want, 9), c = cut(18000 * std::pow(0.022f, u)), loud = 1 - 0.55f * u;
    for (int k = 0; k < 2; k++) {
      ear.l = b[0](a[0](ear.l, c), c);
      ear.r = b[1](a[1](ear.r, c), c);
      if (k == 0 && u < 0.001f) break;
    }
    ear.l = std::tanh(ear.l * loud) * 0.8f;
    ear.r = std::tanh(ear.r * loud) * 0.8f;
  }
};

}  // namespace synth
