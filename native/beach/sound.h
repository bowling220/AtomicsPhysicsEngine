// The sea, steps and knocks are made here from noise and sine waves. Splashes and moving water are recordings
// (assets/sound, CC0) played back at a slightly different speed each time so no two sound the same.
// The GPU says how much is breaking, fizzing and running up the sand near you (sound.comp); rock hits, splashes and
// steps arrive as single events.
#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <string>
#include <thread>
#include <vector>
#pragma comment(lib, "winmm.lib")

struct Sound {
  static constexpr int RATE = 44100, BLOCK = 512, BLOCKS = 4;
  // levels, 0 to about 1, set by the game once a frame
  std::atomic<float> crashL{ 0 }, crashR{ 0 }, fizzL{ 0 }, fizzR{ 0 }, hissL{ 0 }, hissR{ 0 }, under{ 0 }, dig{ 0 };
  // events: strength, taken by the sound thread
  std::atomic<float> wind{ 0 }, rain{ 0 }, thunder{ 0 }, fire{ 0 }, firePan{ 0.5f };   // the first two are levels, thunder is an event
  std::atomic<float> boom{ 0 }, rock{ 0 }, ice{ 0 }, thud{ 0 }, splash{ 0 }, step{ 0 }; std::atomic<bool> stepWet{ false };

  // reads assets/sound: splash_01.wav to splash_15.wav and flow_01.wav to flow_03.wav, 16 bit mono at 44100 Hz.
  // A missing file only leaves that sound out.
  void load(const std::wstring& dir) {
    if (loaded) return; loaded = true;
    for (int i = 0; i < 15; i++) { wchar_t n[32]; swprintf(n, 32, L"\\splash_%02d.wav", i + 1); wav(dir + n, splashes[i]); }
    for (int i = 0; i < 3; i++) { wchar_t n[32]; swprintf(n, 32, L"\\flow_%02d.wav", i + 1); wav(dir + n, flows[i]); }
    for (int i = 0; i < 2; i++) { stream[i].s = &flows[i]; stream[i].pos = i * 9000.f; stream[i].rate = 1; stream[i].loop = true; stream[i].pan = i ? 0.75f : 0.25f; }
  }
  void start() {
    WAVEFORMATEX f{}; f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 2; f.nSamplesPerSec = RATE; f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = RATE * 4; ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (waveOutOpen(&out, WAVE_MAPPER, &f, (DWORD_PTR)ready, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) { out = nullptr; return; }   // no sound card: stay silent
    for (int i = 0; i < BLOCKS; i++) { head[i].lpData = (LPSTR)pcm[i]; head[i].dwBufferLength = BLOCK * 4; waveOutPrepareHeader(out, &head[i], sizeof(WAVEHDR)); head[i].dwFlags |= WHDR_DONE; }
    on = true; th = std::thread([this] {
      SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); float b[BLOCK * 2];
      while (on) { for (int i = 0; i < BLOCKS; i++) if (head[i].dwFlags & WHDR_DONE) { fill(b, BLOCK); for (int k = 0; k < BLOCK * 2; k++) pcm[i][k] = (int16_t)(b[k] * 32000); waveOutWrite(out, &head[i], sizeof(WAVEHDR)); } WaitForSingleObject(ready, 50); }
    });
  }
  void stop() { if (!out) return; on = false; SetEvent(ready); th.join(); waveOutReset(out); for (auto& h : head) waveOutUnprepareHeader(out, &h, sizeof(WAVEHDR)); waveOutClose(out); out = nullptr; }
  ~Sound() { stop(); }

  void fill(float* o, int n) {           // n stereo samples
    const float want[8] = { crashL, crashR, fizzL, fizzR, hissL, hissR, under, dig }; const float dt = 1.0f / RATE;
    if (float e = rock.exchange(0); e > 0) for (int m = 0; m < 5; m++) { static const float ratio[5] = { 1, 1.58f, 2.24f, 2.92f, 4.1f }; const float f0 = 420 + 500 * rnd(); ring(f0 * ratio[m], e * 0.16f / (1 + m), 0.035f / (1 + 0.4f * m), 0, 0.5f); burst = std::max(burst, e * 0.5f); }
    if (float e = ice.exchange(0); e > 0) { burst = std::max(burst, e * 0.9f); pingE = e; pingT = 0; pingP = 0; for (int m = 0; m < 4; m++) ring((700 + 900 * rnd()) * (1 + 0.7f * m), e * 0.10f / (1 + m), 0.02f, -0.4f, 0.3f + 0.4f * rnd()); }
    if (float e = boom.exchange(0); e > 0) { ring(34, e, 0.40f, -0.6f, 0.5f); ring(52, e * 0.8f, 0.22f, -1.2f, 0.4f); ring(83, e * 0.5f, 0.10f, -2.f, 0.6f); burst = std::max(burst, e * 1.5f); spl = std::min(1.2f, spl + 0.8f * e); }
    if (float e = thud.exchange(0); e > 0) { ring(70 + 40 * rnd(), e * 0.5f, 0.06f, -0.3f, 0.5f); burst = std::max(burst, e * 0.3f); }
    if (float e = splash.exchange(0); e > 0) { spl = std::min(1.2f, spl + 0.3f * e); play(&splashes[pick(15)], std::min(2.6f, 1.0f + 2.0f * e), 1.12f - 0.3f * e + 0.12f * rnd(), 0.35f + 0.3f * rnd()); plop = std::min(12.f, plop + e * 8); }
    if (float e = step.exchange(0); e > 0) { foot = e; footWet = stepWet; footT = 0; if (footWet) plop += 4; }
    if (float e = thunder.exchange(0); e > 0) { roll = e; rollT = 0; for (auto& c : clap) c = rnd(); }
    const float windTo = wind, rainTo = rain, fireTo = fire, fp = firePan;
    for (int i = 0; i < n; i++) {
      for (int k = 0; k < 8; k++) lv[k] += (want[k] - lv[k]) * dt * 9;
      const float wl = noise(), wr = noise(), u = lv[6]; float l = 0, r = 0;
      // breaking waves: noise whose brightness grows with the power of the break
      for (int s = 0; s < 2; s++) { const float a = lv[s], c = cut(140 + 1500 * a); float& p = low[s][0]; float& q = low[s][1]; p += ((s ? wr : wl) - p) * c; q += (p - q) * c; (s ? r : l) += q * (1.8f + 3.0f * a) * (0.03f + a); }
      // no made-up hiss for the water running up the sand: it sounded like foam. The recorded streams below carry it.
      hp[0] += (wl - hp[0]) * cut(2600); hp[1] += (wr - hp[1]) * cut(2600);
      // foam makes no sound of its own: its fizz was distracting
      // drops falling back after a splash or a wet step: small recorded splashes, played faster so they sound smaller
      if (plop > 0 && rnd() < plop * 3 * dt) { static const int drops[5] = { 5, 8, 9, 13, 14 }; play(&splashes[drops[pick(5)]], 0.08f + 0.12f * rnd(), 1.25f + 0.4f * rnd(), 0.25f + 0.5f * rnd()); plop -= 1; } plop = std::max(0.f, plop - dt * 4);
      // water running up the sand near you: two recorded streams, louder the more is moving
      { const float m = std::min(1.f, 1.2f * (lv[4] + lv[5])); flowLv += (m - flowLv) * dt * 3; for (auto& v : stream) { v.amp = 0.45f * flowLv; const float x = v.next(); l += x * (1 - v.pan); r += x * v.pan; } }
      // wind: noise through a soft band that wanders up and down with the gusts. No steady hiss in it
      windLv += (windTo - windLv) * dt * 0.8f; rainLv += (rainTo - rainLv) * dt * 1.2f;
      if (windLv > 0.004f) {
        for (int s = 0; s < 2; s++) { gustT[s] -= dt; if (gustT[s] <= 0) { gustT[s] = 0.7f + 2.2f * rnd(); gustTo[s] = rnd(); } gust[s] += (gustTo[s] - gust[s]) * dt * 1.1f;
          const float f = 110 + 420 * windLv * (0.4f + gust[s]), c = cut(f); float* p = air[s]; p[0] += ((s ? wr : wl) - p[0]) * c; p[1] += (p[0] - p[1]) * c; p[2] += (p[1] - p[2]) * c * 0.25f; (s ? r : l) += (p[1] - p[2]) * windLv * (0.5f + 1.5f * gust[s]) * 2.6f; } }
      // rain: a dull patter out of many small soft drops, and a low bed under it
      if (rainLv > 0.004f) {
        for (int s = 0; s < 2; s++) { if (rnd() < (40 + 500 * rainLv) * dt) pat[s] += (0.25f + rnd() * rnd()) * 0.9f; pat[s] *= 1 - dt * 190; float* p = wetN[s]; p[0] += ((s ? wr : wl) - p[0]) * cut(1500); p[1] += (p[0] - p[1]) * cut(1100); p[2] += (p[1] - p[2]) * cut(160); (s ? r : l) += (p[1] - p[2]) * rainLv * (0.30f + 2.2f * pat[s]); } }
      // ice: a sheet of it carries high notes faster than low ones, so a crack far off arrives as a tone that falls
      if (pingE > 0.002f) { pingT += dt; const float f = 190 + 3600 / (1 + 70 * pingT); pingP += f * dt; pingP -= std::floor(pingP); const float a = std::sin(6.2831853f * pingP) * pingE * 0.22f * std::min(1.f, pingT * 400); pingE *= 1 - dt * 5.5f; l += a * (0.8f + 0.2f * std::sin(pingT * 31)); r += a * (0.8f - 0.2f * std::sin(pingT * 31)); }
      // fire: a soft fluttering roar, and sap that cracks in the wood: short dry snaps, now and then a loud one
      fireLv += (fireTo - fireLv) * dt * 2.5f; if (fireLv > 0.003f) {
        flut[0] += (wl - flut[0]) * cut(9); flut[1] += (wr - flut[1]) * cut(420); flut[2] += (flut[1] - flut[2]) * cut(90); const float roar = (flut[1] - flut[2]) * (0.6f + 14.f * std::fabs(flut[0])) * 1.1f * fireLv;
        if (rnd() < (5 + 26 * fireLv) * dt) { snap = std::max(snap, (rnd() < 0.12f ? 0.9f : 0.12f + 0.3f * rnd()) * std::sqrt(fireLv)); snapCut = 1800 + 5200 * rnd(); snapPan = std::clamp(fp + 0.3f * (rnd() - 0.5f), 0.f, 1.f); } snap *= 1 - dt * 420; flut[3] += (wr - flut[3]) * cut(snapCut); const float c = (flut[3] - flut[1]) * snap * 1.5f; l += roar * (1 - fp) * 1.4f + c * (1 - snapPan); r += roar * fp * 1.4f + c * snapPan; }
      // thunder: a crack if it is near, then claps that roll on, each from another part of the stroke
      if (roll > 0) {
        rollT += dt; float e = 0; for (int k = 0; k < 6; k++) { const float t = rollT - clap[k] * (1.2f + 2.4f * (1 - roll)) * (k > 0); if (t > 0) e += std::min(1.f, t * 25) * std::exp(-t * (1.1f + 0.8f * clap[(k + 1) % 6])) * (k ? 0.45f : 0.8f); }
        const float c = cut(60 + 260 * roll * std::exp(-rollT * 1.4f)); low2[0] += (wl - low2[0]) * c; low2[1] += (low2[0] - low2[1]) * c; const float x = low2[1] * e * roll * 9 + (mid[0] - mid[1]) * roll * roll * 1.6f * std::exp(-rollT * 14); l += x; r += x * 0.9f; if (rollT > 12) roll = 0; }
      for (auto& v : plays) if (v.s) { const float x = v.next(); l += x * (1 - v.pan); r += x * v.pan; }
      // splash, knocks, digging, steps: short shaped noise
      mid[0] += (wl - mid[0]) * cut(2200); mid[1] += (mid[0] - mid[1]) * cut(350); const float band = mid[0] - mid[1]; spl *= 1 - dt * 5; burst *= 1 - dt * 45; float b = band * (1.6f * spl + 1.2f * burst); gritt += (rnd() - gritt) * cut(60); b += (wr - hp[1]) * 0.5f * lv[7] * gritt;
      if (foot > 0) { footT += dt; const float e = std::min(footT / 0.012f, 1.f) * std::exp(-std::max(0.f, footT - 0.012f) / (footWet ? 0.07f : 0.045f)); b += (footWet ? band * 1.1f : band * 0.5f + (wl - hp[0]) * 0.25f * (gritt + 0.5f)) * foot * e; if (footT > 0.5f) foot = 0; }
      for (auto& v : voice) if (v.amp > 1e-4f) { v.ph += v.f * dt; v.ph -= std::floor(v.ph); v.f *= 1 + v.up * dt; const float s = std::sin(v.ph * 6.2831853f) * v.amp; l += s * (1 - v.pan); r += s * v.pan; v.amp *= 1 - dt / v.len; }
      l += b; r += b; const float c = cut(18000 * std::pow(0.022f, u));   // under water only the low part gets through, and you hear a low rumble
      for (int k = 0; k < 2; k++) { out1[0] += (l - out1[0]) * c; out1[1] += (r - out1[1]) * c; l = out2[0] += (out1[0] - out2[0]) * c; r = out2[1] += (out1[1] - out2[1]) * c; }
      o[2 * i] = std::tanh(l * (1 - 0.55f * u)) * 0.8f; o[2 * i + 1] = std::tanh(r * (1 - 0.55f * u)) * 0.8f;
    }
  }

private:
  struct Clip { std::vector<float> d; };
  struct Play {            // one recording being played
    const Clip* s = nullptr; float pos = 0, rate = 1, amp = 0, pan = 0.5f; bool loop = false;
    float next() {
      if (!s || s->d.size() < 2) { s = loop ? s : nullptr; return 0; }
      const size_t n = s->d.size(); size_t i = (size_t)pos; const float f = pos - i, a = s->d[i % n], b = s->d[(i + 1) % n]; pos += rate;
      if (pos >= n - 1) { if (loop) pos -= n - 1; else s = nullptr; }
      return (a + (b - a) * f) * amp;
    }
  } plays[16], stream[2];
  Clip splashes[15], flows[3]; bool loaded = false; int nextPlay = 0; float pingE = 0, pingT = 0, pingP = 0, flowLv = 0, fireLv = 0, flut[4] = {}, snap = 0, snapCut = 3000, snapPan = 0.5f;
  int pick(int n) { return std::min(n - 1, int(rnd() * n)); }
  void play(const Clip* c, float amp, float rate, float pan) { if (c->d.empty()) return; plays[nextPlay] = { c, 0, rate, amp, pan, false }; nextPlay = (nextPlay + 1) % 16; }
  static void wav(const std::wstring& path, Clip& c) {   // 16 bit PCM; the first channel if there are more
    FILE* f = _wfopen(path.c_str(), L"rb"); if (!f) return; std::vector<uint8_t> b; uint8_t t[65536]; size_t k; while ((k = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + k); fclose(f);
    if (b.size() < 44 || memcmp(b.data(), "RIFF", 4) || memcmp(b.data() + 8, "WAVE", 4)) return; int ch = 1, bits = 16; size_t p = 12;
    while (p + 8 <= b.size()) { uint32_t len; memcpy(&len, &b[p + 4], 4); if (!memcmp(&b[p], "fmt ", 4) && p + 24 <= b.size()) { ch = b[p + 10] | b[p + 11] << 8; bits = b[p + 22] | b[p + 23] << 8; }
      if (!memcmp(&b[p], "data", 4)) { if (bits != 16 || ch < 1) return; const size_t n = std::min<size_t>(len, b.size() - p - 8) / (2 * ch); c.d.resize(n); for (size_t i = 0; i < n; i++) { int16_t v; memcpy(&v, &b[p + 8 + i * 2 * ch], 2); c.d[i] = v / 32768.f; } return; }
      p += 8 + len + (len & 1); }
  }
  struct Voice { float f = 0, amp = 0, len = 1, up = 0, ph = 0, pan = 0.5f; } voice[48]; int next = 0; uint32_t seed = 2463534242u;
  float windLv = 0, rainLv = 0, gust[2] = {}, gustTo[2] = {}, gustT[2] = {}, air[2][3] = {}, pat[2] = {}, wetN[2][3] = {}, roll = 0, rollT = 0, clap[6] = {}, low2[2] = {};
  float lv[8] = {}, low[2][2] = {}, hp[2] = {}, mid[2] = {}, out1[2] = {}, out2[2] = {}, slow = 0, gritt = 0, burst = 0, spl = 0, plop = 0, foot = 0, footT = 0; bool footWet = false;
  HWAVEOUT out = nullptr; HANDLE ready = nullptr; WAVEHDR head[BLOCKS] = {}; int16_t pcm[BLOCKS][BLOCK * 2] = {}; std::thread th; std::atomic<bool> on{ false };
  float rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (seed >> 8) / 16777216.0f; }
  float noise() { return rnd() * 2 - 1; }
  static float cut(float hz) { const float x = 6.2831853f * hz / RATE; return x / (1 + x); }   // one-pole low-pass factor
  void ring(float f, float amp, float len, float up, float pan) { voice[next] = { std::min(f, 9000.f), amp, len, up, 0, pan }; next = (next + 1) % 48; }
};
