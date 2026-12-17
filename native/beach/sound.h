// All sound is made here from noise and sine waves. The GPU says how much is breaking, fizzing and running up the sand
// near you (sound.comp); rock hits, splashes and steps arrive as single events.
#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>
#pragma comment(lib, "winmm.lib")

struct Sound {
  static constexpr int RATE = 44100, BLOCK = 512, BLOCKS = 4;
  // levels, 0 to about 1, set by the game once a frame
  std::atomic<float> crashL{ 0 }, crashR{ 0 }, fizzL{ 0 }, fizzR{ 0 }, hissL{ 0 }, hissR{ 0 }, under{ 0 }, dig{ 0 };
  // events: strength, taken by the sound thread
  std::atomic<float> boom{ 0 }, rock{ 0 }, thud{ 0 }, splash{ 0 }, step{ 0 }; std::atomic<bool> stepWet{ false };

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
    if (float e = boom.exchange(0); e > 0) { ring(34, e, 0.40f, -0.6f, 0.5f); ring(52, e * 0.8f, 0.22f, -1.2f, 0.4f); ring(83, e * 0.5f, 0.10f, -2.f, 0.6f); burst = std::max(burst, e * 1.5f); spl = std::min(1.2f, spl + 0.8f * e); }
    if (float e = thud.exchange(0); e > 0) { ring(70 + 40 * rnd(), e * 0.5f, 0.06f, -0.3f, 0.5f); burst = std::max(burst, e * 0.3f); }
    if (float e = splash.exchange(0); e > 0) { spl = std::min(1.2f, spl + e); plop = std::min(40.f, plop + e * 30); }
    if (float e = step.exchange(0); e > 0) { foot = e; footWet = stepWet; footT = 0; if (footWet) plop += 4; }
    for (int i = 0; i < n; i++) {
      for (int k = 0; k < 8; k++) lv[k] += (want[k] - lv[k]) * dt * 9;
      const float wl = noise(), wr = noise(), u = lv[6]; float l = 0, r = 0;
      // breaking waves: noise whose brightness grows with the power of the break
      for (int s = 0; s < 2; s++) { const float a = lv[s], c = cut(140 + 1500 * a); float& p = low[s][0]; float& q = low[s][1]; p += ((s ? wr : wl) - p) * c; q += (p - q) * c; (s ? r : l) += q * (1.8f + 3.0f * a) * (0.03f + a); }
      // the sheet of water running up the sand, and foam: thin bright noise
      hp[0] += (wl - hp[0]) * cut(2600); hp[1] += (wr - hp[1]) * cut(2600); slow += (noise() - slow) * cut(3); const float flick = 0.8f + 12 * slow; l += (wl - hp[0]) * (0.16f * lv[4] + 0.05f * lv[2]) * flick; r += (wr - hp[1]) * (0.16f * lv[5] + 0.05f * lv[3]) * flick;
      // single bubbles popping: a bubble of radius r rings at 3.26 / r hertz (Minnaert)
      if (rnd() < (lv[2] + lv[3]) * 260 * dt) { const float rad = 0.0006f + 0.0016f * rnd() * rnd(); ring(3.26f / rad, 0.012f + 0.03f * rnd(), 0.004f + rad * 2, 0.4f, lv[3] / (lv[2] + lv[3] + 1e-4f) * 0.6f + 0.4f * rnd()); }
      if (plop > 0 && rnd() < plop * 9 * dt) { const float rad = 0.003f + 0.010f * rnd(); ring(3.26f / rad, 0.10f, 0.020f + rad, 2.5f, 0.3f + 0.4f * rnd()); plop -= 1; } plop = std::max(0.f, plop - dt * 4);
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
  struct Voice { float f = 0, amp = 0, len = 1, up = 0, ph = 0, pan = 0.5f; } voice[48]; int next = 0; uint32_t seed = 2463534242u;
  float lv[8] = {}, low[2][2] = {}, hp[2] = {}, mid[2] = {}, out1[2] = {}, out2[2] = {}, slow = 0, gritt = 0, burst = 0, spl = 0, plop = 0, foot = 0, footT = 0; bool footWet = false;
  HWAVEOUT out = nullptr; HANDLE ready = nullptr; WAVEHDR head[BLOCKS] = {}; int16_t pcm[BLOCKS][BLOCK * 2] = {}; std::thread th; std::atomic<bool> on{ false };
  float rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (seed >> 8) / 16777216.0f; }
  float noise() { return rnd() * 2 - 1; }
  static float cut(float hz) { const float x = 6.2831853f * hz / RATE; return x / (1 + x); }   // one-pole low-pass factor
  void ring(float f, float amp, float len, float up, float pan) { voice[next] = { std::min(f, 9000.f), amp, len, up, 0, pan }; next = (next + 1) % 48; }
};
