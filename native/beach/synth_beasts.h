// The animals heard: hooves, a deer's bark of alarm, the grunt and the angry roar of a boar. A voice is a buzz of the throat
// through the hollows of the head, with breath in it; a hoof is a dull knock and the click of horn.
#pragma once
#include "synth_hits.h"

namespace synth {

struct Animals {
  struct Beat {
    float amp = 0;
    Colour earth, horn;
  } beat[4];

  int next = 0;
  // the call that sounds now. what: 0 bark, 1 snort, 2 grunt, 3 the roar of a charge
  float loud = 0, t = 0, phase = 0, pan = 0.5f, pitch = 1;
  int what = 0;
  Colour low, high, air;

  void hoof(float e) {
    beat[next].amp = e;
    next = (next + 1) % 4;
  }

  void call(float e, int kind, float where) {
    if (loud > e && t < 0.2f) return;
    loud = e;
    what = kind;
    pan = where;
    t = phase = 0;
    pitch = pitch > 1 ? 0.93f : 1.08f;
  }

  void add(Ear& ear, const Noise& n) {
    for (Beat& b : beat) {
      if (b.amp < 1e-4f) continue;
      ear.add((b.earth(n.l, 170, 0.5f) * 2.4f + b.horn(n.r, 1300, 0.35f) * 0.45f) * b.amp, 0.5f);
      b.amp *= 1 - DT * 55;
    }
    if (loud <= 0) return;
    t += DT;
    // how long it lasts, the note of the throat and where the head rings
    const float len = what == 0 ? 0.24f : what == 1 ? 0.30f : what == 2 ? 0.42f : 0.85f;
    if (t > len) {
      loud = 0;
      return;
    }
    const float u = t / len, rise = std::min(1.f, t * 70), env = rise * (1 - u) * (1 - u * 0.3f);
    float x;
    if (what == 1) x = air(n.l, 900 + 700 * (1 - u), 0.5f) * 0.9f;  // breath blown out
    else {
      const float note = pitch * (what == 0 ? 360 - 130 * u : what == 2 ? 95 - 18 * u : 130 + 120 * std::sin(3.1416f * u));
      phase += note * (1 + 0.20f * n.l) * DT;
      phase -= std::floor(phase);
      const float buzz = (phase < 0.35f ? 1.f : -0.5f) + 0.6f * n.r;
      x = low(buzz, what == 0 ? 620.f : 380.f, 0.22f) * 0.55f + high(buzz, what == 0 ? 1450.f : 1050.f, 0.18f) * 0.28f;
      // a grunt comes in pulses
      if (what >= 2) x *= 0.55f + 0.45f * std::sin(TAU * t * (what == 2 ? 11.f : 24.f));
    }
    ear.add(x * env * loud * 0.9f, pan);  // heard over the recorded woods (a forest bed peaks near 0.6)
  }
};

}  // namespace synth
