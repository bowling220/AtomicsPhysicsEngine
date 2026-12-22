// What you hear. The game sets levels once a frame and drops events in; a thread of its own mixes the sources in synth.h and
// feeds the sound card. The GPU says how much water is breaking and running near you (sound.comp).
#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <atomic>
#include <thread>
#include "synth_hits.h"
#include "synth_life.h"
#pragma comment(lib, "winmm.lib")

struct Sound {
  static constexpr int RATE = synth::RATE, BLOCK = 512, BLOCKS = 4;
  // levels, 0 to about 1
  std::atomic<float> crashL{ 0 }, crashR{ 0 }, fizzL{ 0 }, fizzR{ 0 }, hissL{ 0 }, hissR{ 0 }, under{ 0 }, dig{ 0 };
  std::atomic<float> wind{ 0 }, rain{ 0 }, fire{ 0 }, firePan{ 0.5f };
  // events: how strong. The sound thread takes them
  std::atomic<float> thunder{ 0 }, boom{ 0 }, rock{ 0 }, ice{ 0 }, thud{ 0 }, splash{ 0 }, step{ 0 };
  std::atomic<float> creak{ 0 };
  std::atomic<bool> stepWet{ false }, stepLeft{ false };
  std::atomic<int> stepOn{ 0 };  // synth::Steps::On

  // where you are, and how loud its living things are
  struct Place {
    std::atomic<float> trees{ 0 }, treesPan{ 0.5f }, day{ 1 }, jungle{ 0 }, blossom{ 0 }, desert{ 0 }, cold{ 0 }, shore{ 0 },
        echo{ 0 }, life{ 0 }, leaves{ 0 };
  } place;

  void start() {
    WAVEFORMATEX f{};
    f.wFormatTag = WAVE_FORMAT_PCM;
    f.nChannels = 2;
    f.nSamplesPerSec = RATE;
    f.wBitsPerSample = 16;
    f.nBlockAlign = 4;
    f.nAvgBytesPerSec = RATE * 4;
    ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    // no sound card: stay silent
    if (waveOutOpen(&out, WAVE_MAPPER, &f, (DWORD_PTR)ready, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
      out = nullptr;
      return;
    }
    for (int i = 0; i < BLOCKS; i++) {
      head[i].lpData = (LPSTR)pcm[i];
      head[i].dwBufferLength = BLOCK * 4;
      waveOutPrepareHeader(out, &head[i], sizeof(WAVEHDR));
      head[i].dwFlags |= WHDR_DONE;
    }
    on = true;
    th = std::thread([this] { feed(); });
  }

  void stop() {
    if (!out) return;
    on = false;
    SetEvent(ready);
    th.join();
    waveOutReset(out);
    for (auto& h : head) waveOutUnprepareHeader(out, &h, sizeof(WAVEHDR));
    waveOutClose(out);
    out = nullptr;
  }

  ~Sound() { stop(); }

  void fill(float* to, int n) {  // n stereo samples
    takeEvents();
    const float moving = std::min(1.f, 1.2f * (hissL + hissR)), crash[2] = { crashL, crashR }, windTo = wind, rainTo = rain,
                fireTo = fire, firePlace = firePan, digTo = dig, underTo = under, foam[2] = { fizzL, fizzR };
    const synth::Place here{ place.trees,  place.treesPan, place.day,   place.jungle, place.blossom,
                             place.desert, place.cold,     place.shore, place.echo };
    const float life = place.life, rustle = place.leaves, rough = std::min(1.f, 1.6f * rainTo + 0.5f * windTo * windTo);
    for (int i = 0; i < n; i++) {
      const synth::Noise now = noise();
      synth::Ear ear;
      surf.add(ear, now, crash[0], crash[1]);
      water.add(ear, now, moving, rnd);
      gale.add(ear, now, windTo, rnd);
      shower.add(ear, now, rainTo, rnd);
      ping.add(ear);
      flames.add(ear, now, fireTo, firePlace, rnd);
      storm.add(ear, now);
      ground.add(ear, now, digTo, rnd);
      fizz.add(ear, now, foam[0], foam[1], rnd);
      leaves.add(ear, now, rustle, here.treesPan, here.cold, rnd);
      night.add(ear, here, now, life, rough, rnd);
      synth::Ear hard;  // the short loud sounds, which come back from the land
      stone.add(hard, now);
      blast.add(hard, now);
      blow.add(hard, now);
      ear.l += hard.l;
      ear.r += hard.r;
      const float back = birds.add(ear, here, now, life, rough, rnd) + steps.add(ear, rnd) + trunk.add(ear, now, rnd) +
                         0.35f * (hard.l + hard.r);
      echo.add(ear, back, here.echo);
      ears.change(ear, underTo);
      to[2 * i] = ear.l;
      to[2 * i + 1] = ear.r;
    }
  }

private:
  void feed() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    float b[BLOCK * 2];
    while (on) {
      for (int i = 0; i < BLOCKS; i++)
        if (head[i].dwFlags & WHDR_DONE) {
          fill(b, BLOCK);
          for (int k = 0; k < BLOCK * 2; k++) pcm[i][k] = (int16_t)(b[k] * 32000);
          waveOutWrite(out, &head[i], sizeof(WAVEHDR));
        }
      WaitForSingleObject(ready, 50);
    }
  }

  void takeEvents() {
    if (float e = rock.exchange(0); e > 0) stone.burst(0.75f * e, rnd.between(0.75f, 1.15f), rnd);
    if (float e = ice.exchange(0); e > 0) {
      stone.burst(0.6f * e, 1.9f, rnd);
      ping.crack(e);
    }
    if (float e = boom.exchange(0); e > 0) {
      blast.go(e);
      ground.debris(0.35f * e);
    }
    if (float e = thud.exchange(0); e > 0) blow.go(e);
    if (float e = splash.exchange(0); e > 0) water.hit(std::min(e, 1.f), rnd.between(0.35f, 0.65f));
    if (float e = step.exchange(0); e > 0) {
      if (!stepWet) steps.step(e, (synth::Steps::On)stepOn.load(), stepLeft);
      else {
        ground.step(e, true);
        water.hit(0.10f * e, 0.5f);
        water.drip(4);
      }
    }
    if (float e = creak.exchange(0); e > 0) trunk.start(e);
    if (float e = thunder.exchange(0); e > 0) storm.strike(e, rnd);
  }

  synth::Noise noise() {
    synth::Noise n;
    n.l = rnd.noise();
    n.r = rnd.noise();
    n.highL = n.l - high[0](n.l, synth::cut(2600));
    n.highR = n.r - high[1](n.r, synth::cut(2600));
    const float m = mid[0](n.l, synth::cut(2200));
    n.band = m - mid[1](m, synth::cut(350));
    return n;
  }

  synth::Random rnd;
  synth::Low high[2], mid[2];
  synth::Stone stone;
  synth::Blast blast;
  synth::Thud blow;
  synth::Water water;
  synth::Surf surf;
  synth::Wind gale;
  synth::Rain shower;
  synth::IcePing ping;
  synth::Fire flames;
  synth::Thunder storm;
  synth::Ground ground;
  synth::Under ears;
  synth::Birds birds;
  synth::Night night;
  synth::Leaves leaves;
  synth::Fizz fizz;
  synth::Steps steps;
  synth::Creak trunk;
  synth::Echo echo;
  HWAVEOUT out = nullptr;
  HANDLE ready = nullptr;
  WAVEHDR head[BLOCKS] = {};
  int16_t pcm[BLOCKS][BLOCK * 2] = {};
  std::thread th;
  std::atomic<bool> on{ false };
};
