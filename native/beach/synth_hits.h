// Stone that breaks, blasts and dull blows. None of them has a note: a lump of stone or earth is stopped by its own grain within
// thousandths of a second, so what is heard is noise, coloured by how large the pieces are
#pragma once
#include "synth.h"

namespace synth {

// noise through a weak resonance: f its middle in Hz, damp 1 for next to no ring, less for more
struct Colour {
  float low = 0, band = 0;

  float operator()(float x, float f, float damp) {
    const float k = 2 * std::sin(PI_ * std::min(f, 7000.f) * DT);
    low += k * band;
    band += k * (x - low - 2 * damp * band);
    return band;
  }

  static constexpr float PI_ = 3.14159265f;
};

// ---- stone: a crack that opens in jerks, the body of the lump, then the pieces that knock against each other as they fall
struct Stone {
  struct Knock {
    float wait = 0, amp = 0, f = 0, len = 1, pan = 0.5f;
    Colour colour;
  } knock[40];

  int next = 0;
  float body = 0;
  Colour deep;

  void piece(float wait, float amp, float f, float len, float pan) {
    knock[next] = { wait, amp, f, len, pan, {} };
    next = (next + 1) % 40;
  }

  // e: how hard, 0 to 1. bright: 1 for stone, more for ice
  void burst(float e, float bright, Random& rnd) {
    body = std::max(body, e);
    for (int i = 0; i < 5; i++)
      piece(i * rnd.between(0.002f, 0.009f), e * rnd.between(0.6f, 1.2f), bright * rnd.between(420, 1700),
            rnd.between(0.004f, 0.010f), rnd.between(0.40f, 0.60f));
    const int n = 5 + int(17 * e);
    for (int i = 0; i < n; i++) {
      const float t = rnd(), big = rnd() * rnd();
      piece(0.05f + (0.20f + 0.65f * e) * t * t, e * (0.10f + 0.45f * big) * (1.1f - t), bright * (1900 - 1500 * std::sqrt(big)),
            0.004f + 0.012f * big, rnd.between(0.25f, 0.75f));
    }
  }

  void add(Ear& ear, const Noise& n) {
    if (body > 1e-4f) {
      ear.add(deep(n.l, 150, 0.8f) * body * 2.6f, 0.5f);
      body *= 1 - DT * 24;
    }
    for (Knock& k : knock) {
      if (k.amp < 1e-4f) continue;
      if (k.wait > 0) {
        k.wait -= DT;
        continue;
      }
      ear.add(k.colour(n.r, k.f, 0.45f) * k.amp * 1.5f, k.pan);
      k.amp *= 1 - DT / k.len;
    }
  }
};

// ---- a blast: the shock, a push of air that sinks below hearing, and a long roll that grows duller as the fire cools
struct Blast {
  float power = 0, t = 0, phase = 0;
  Low a, b, c, d, slow;

  void go(float e) {
    if (e < power * std::exp(-t * 1.5f)) return;  // a louder one is still at work
    power = e;
    t = phase = 0;
  }

  void add(Ear& ear, const Noise& n) {
    if (power <= 0) return;
    t += DT;
    const float shock = std::exp(-t * 55),
                roll = std::min(1.f, t * 90) * (0.75f * std::exp(-t * 3.2f) + 0.30f * std::exp(-t * 0.95f)),
                k = cut(70 + 2600 * std::exp(-t * 7) + 260 * std::exp(-t * 1.2f)), rumble = 1 + 9 * slow(n.l, cut(7));
    phase += (26 + 46 * std::exp(-t * 9)) * DT;
    const float push = std::sin(TAU * phase) * std::exp(-t * 4.5f) * std::min(1.f, t * 300) * 0.85f,
                loud = power * roll * std::fabs(rumble) * 3.4f;
    ear.l += power * (push + n.l * shock * 0.9f) + b(a(n.l, k), k) * loud;
    ear.r += power * (push + n.r * shock * 0.9f) + d(c(n.r, k), k) * loud;
    if (t > 7) power = 0;
  }
};

// ---- something heavy set down on earth: soft, low and over at once
struct Thud {
  float amp = 0, t = 0, phase = 0;
  Colour colour;

  void go(float e) {
    amp = e;
    t = phase = 0;
  }

  void add(Ear& ear, const Noise& n) {
    if (amp < 1e-4f) return;
    t += DT;
    phase += (48 + 60 * std::exp(-t * 40)) * DT;
    const float rise = std::min(1.f, t * 350);
    ear.add((std::sin(TAU * phase) * 0.55f + colour(n.l, 210, 0.7f) * 1.5f) * amp * rise, 0.5f);
    amp *= 1 - DT * 19;
  }
};

}  // namespace synth
