// Recorded sounds. tools/pack_sounds.py makes one file of them (native/sound/real.pack), the build puts it inside the program,
// and here they are played: beds that go round without a seam, and single sounds with small changes of pitch, so that no two are
// the same. Kept as 4-bit ADPCM and unpacked while they play. A sound that is not in the pack is made by synth.h instead.
#pragma once
#include <cstring>
#include <vector>
#include "synth.h"

namespace real {

// the same order as in tools/pack_sounds.py
enum Group {
  SEA, SHORE, WIND, LEAVES, RAIN, FIRE, FOREST, SEABIRDS, CRICKETS, FROGS, CICADAS, STREAM, UNDER, DIG, BEDS,
  THUNDER = BEDS, BIRD, OWL, SPLASH, PLOP, BLAST, BLASTFAR, ROCK, ICE, AXE, CREAK,
  STEP_GRASS, STEP_GRAVEL, STEP_SNOW, STEP_WOOD, STEP_WET, STEP_EARTH, LAKE, GROUPS
};

struct Clip {
  const uint8_t* data = nullptr;
  int channels = 1, frames = 0, block = 0;  // block: bytes

  int inBlock() const { return (block - 4 * channels) * 2 / channels + 1; }
};

// one clip being played. Blocks of IMA ADPCM as in a wave file: a sample and a step to begin with, then four bits a sample,
// eight samples of one side after eight of the other
struct Reader {
  const Clip* clip = nullptr;
  int at = 0, have = -1;  // the frame wanted next; the block that is unpacked
  float part = 0;
  int16_t pcm[2][2048];

  void unpack(int b) {
    static constexpr int NEXT[16] = { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };
    static constexpr int STEP[89] = { 7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,
                                      25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,
                                      88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,   253,   279,
                                      307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,   876,   963,
                                      1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749,  3024,  3327,
                                      3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493,  10442, 11487,
                                      12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
    const int C = clip->channels, n = clip->inBlock();
    const uint8_t* q = clip->data + size_t(b) * clip->block;
    for (int c = 0; c < C; c++) {
      const uint8_t* h = q + 4 * c;
      int v = int16_t(h[0] | h[1] << 8), k = std::min<int>(h[2], 88);
      pcm[c][0] = (int16_t)v;
      for (int i = 1; i < n; i++) {
        const int j = i - 1;
        const uint8_t two = q[4 * C + (j / 8 * C + c) * 4 + (j % 8) / 2];
        const int d = j & 1 ? two >> 4 : two & 15, s = STEP[k];
        int e = s >> 3;
        if (d & 1) e += s >> 2;
        if (d & 2) e += s >> 1;
        if (d & 4) e += s;
        v = std::clamp(d & 8 ? v - e : v + e, -32768, 32767);
        k = std::clamp(k + NEXT[d], 0, 88);
        pcm[c][i] = (int16_t)v;
      }
    }
    have = b;
  }

  void frame(int i, float& l, float& r) {
    const int n = clip->inBlock(), b = i / n;
    if (b != have) unpack(b);
    l = pcm[0][i - b * n] / 32768.f;
    r = clip->channels > 1 ? pcm[1][i - b * n] / 32768.f : l;
  }

  float was[2] = {}, is[2] = {};

  void open(const Clip& c, int from) {
    clip = &c;
    have = -1;
    at = from % c.frames;
    part = 0;
    frame(at, is[0], is[1]);
    was[0] = is[0];
    was[1] = is[1];
  }

  // the next sample at this speed; false: it is over
  bool next(float speed, bool round, float& l, float& r) {
    part += speed;
    while (part >= 1) {
      part -= 1;
      if (++at >= clip->frames) {
        if (!round) return false;
        at = 0;
      }
      was[0] = is[0];
      was[1] = is[1];
      frame(at, is[0], is[1]);
    }
    l = was[0] + (is[0] - was[0]) * part;
    r = was[1] + (is[1] - was[1]) * part;
    return true;
  }
};

struct Player {
  std::vector<Clip> clips[GROUPS];

  // the pack: "AVSP", how many; for each: group, sides, frames, bytes in a block, where it begins, bytes. All of 32 bits
  bool open(const uint8_t* p, size_t bytes) {
    uint32_t n;
    if (!p || bytes < 8 || memcmp(p, "AVSP", 4)) return false;
    memcpy(&n, p + 4, 4);
    if (n > 4096 || bytes < 8 + n * size_t(24)) return false;
    for (uint32_t i = 0; i < n; i++) {
      uint32_t h[6];
      memcpy(h, p + 8 + i * size_t(24), 24);
      const Clip c{ p + h[4], (int)h[1], (int)h[2], (int)h[3] };
      if (h[0] >= GROUPS || h[1] < 1 || h[1] > 2 || h[3] <= 4 * h[1] || h[2] < 1 || size_t(h[4]) + h[5] > bytes) return false;
      if (c.inBlock() > 2048 || size_t((h[2] - 1) / c.inBlock() + 1) * h[3] > h[5]) return false;
      clips[h[0]].push_back(c);
    }
    return true;
  }

  bool has(Group g) const { return !clips[g].empty(); }

  struct Bed {
    Reader reader;
    synth::Glide l, r;
    bool on = false;
  } bed[BEDS];

  void loop(synth::Ear& ear, Group g, float left, float right, synth::Random& rnd, float quick = 2) {
    Bed& b = bed[g];
    const float vl = b.l(left, quick), vr = b.r(right, quick);
    if (vl + vr < 0.0008f || !has(g)) {
      b.on = false;
      return;
    }
    if (!b.on) {
      const Clip& c = clips[g][0];
      b.reader.open(c, int(rnd() * (c.frames - 1)));
      b.on = true;
    }
    float x, y;
    b.reader.next(1, true, x, y);
    ear.l += x * vl;
    ear.r += y * vr;
  }

  struct Shot {
    Reader reader;
    float loud = 0, pan = 0.5f, speed = 1;
    int group = 0;
    synth::Low far_[2];
    float open = 1;  // 1: near and bright, less: duller
  } shot[20];

  int last[GROUPS] = {};

  // pitch: 1 as recorded. open: how much of the high notes arrives
  void play(Group g, float loud, float pan, float pitch, synth::Random& rnd, float open = 1) {
    const int n = (int)clips[g].size();
    if (!n || loud <= 0) return;
    int k = int(rnd() * n) % n;
    if (n > 1 && k == last[g]) k = (k + 1) % n;  // never the same one twice
    last[g] = k;
    Shot* to = shot;
    for (Shot& s : shot) {
      if (s.loud <= 0) {
        to = &s;
        break;
      }
      if (s.loud < to->loud) to = &s;
    }
    to->reader.open(clips[g][k], 0);
    to->loud = loud;
    to->pan = pan;
    to->speed = pitch;
    to->group = g;
    to->open = open;
    to->far_[0] = to->far_[1] = {};
  }

  bool sounding(Group g) const {
    for (const Shot& s : shot)
      if (s.loud > 0 && s.group == g) return true;
    return false;
  }

  // returns what the echo hears
  float add(synth::Ear& ear) {
    float send = 0;
    for (Shot& s : shot) {
      if (s.loud <= 0) continue;
      float l, r;
      if (!s.reader.next(s.speed, false, l, r)) {
        s.loud = 0;
        continue;
      }
      if (s.open < 0.99f) {
        const float c = synth::cut(500 + 11000 * s.open * s.open);
        l = s.far_[0](l, c);
        r = s.far_[1](r, c);
      }
      ear.l += l * s.loud * std::min(1.f, 2 - 2 * s.pan);
      ear.r += r * s.loud * std::min(1.f, 2 * s.pan);
      send += (l + r) * s.loud * 0.18f;
    }
    return send;
  }
};

}  // namespace real
