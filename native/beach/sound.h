// What you hear. The game sets levels once a frame and drops events in; a thread of its own mixes the recordings (real.h), and
// for what was not recorded the sources in synth.h, and feeds the sound card. The GPU says how much water is breaking and running near you (sound.comp).
#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <xmmintrin.h>
#include <atomic>
#include <thread>
#include "synth_hits.h"
#include "synth_life.h"
#include "synth_beasts.h"
#include "real.h"
#pragma comment(lib, "winmm.lib")

struct Sound {
  static constexpr int RATE = synth::RATE, BLOCK = 512, BLOCKS = 4;
  // levels, 0 to about 1
  std::atomic<float> crashL{ 0 }, crashR{ 0 }, fizzL{ 0 }, fizzR{ 0 }, hissL{ 0 }, hissR{ 0 }, under{ 0 }, dig{ 0 };
  std::atomic<float> wind{ 0 }, rain{ 0 }, fire{ 0 }, firePan{ 0.5f };
  // events: how strong. The sound thread takes them
  std::atomic<float> thunder{ 0 }, boom{ 0 }, rock{ 0 }, ice{ 0 }, thud{ 0 }, splash{ 0 }, step{ 0 };
  std::atomic<float> creak{ 0 }, chop{ 0 }, clang{ 0 }, hiss{ 0 };
  std::atomic<float> hoof{ 0 }, call{ 0 }, callPan{ 0.5f };  // the animals of the land
  std::atomic<int> callKind{ 0 };
  std::atomic<bool> stepWet{ false }, stepLeft{ false };
  std::atomic<int> stepOn{ 0 };  // synth::Steps::On

  // where you are, and how loud its living things are
  struct Place {
    std::atomic<float> trees{ 0 }, treesPan{ 0.5f }, day{ 1 }, jungle{ 0 }, blossom{ 0 }, desert{ 0 }, cold{ 0 }, shore{ 0 },
        echo{ 0 }, life{ 0 }, leaves{ 0 };
  } place;

  Sound() {
    if (const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(20), MAKEINTRESOURCEW(10)))
      tape.open((const uint8_t*)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r));
  }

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
    sing(here, life, rough, n);
    const float calm = 1 - rough, warm = (1 - here.cold) * calm, dark = 1 - here.day, side = here.treesPan;
    for (int i = 0; i < n; i++) {
      const synth::Noise now = noise();
      synth::Ear ear;
      using namespace real;
      // the open sea has the breakers, a quiet shore the small waves on its stones
      auto bed = [&](Group g, float much, float pan = 0.5f, float quick = 2) {
        tape.loop(ear, g, much * std::min(1.f, 2 - 2 * pan), much * std::min(1.f, 2 * pan), rnd, quick);
      };
      if (tape.has(SEA)) tape.loop(ear, SEA, 1.9f * crash[0], 1.9f * crash[1], rnd, 5);
      else surf.add(ear, now, crash[0], crash[1]);
      if (tape.has(SHORE)) tape.loop(ear, SHORE, 0.8f * foam[0], 0.8f * foam[1], rnd, 4);
      else fizz.add(ear, now, foam[0], foam[1], rnd);
      if (tape.has(STREAM)) bed(STREAM, 0.9f * moving);
      water.add(ear, now, tape.has(STREAM) ? 0 : moving, rnd);
      if (tape.has(WIND)) bed(WIND, 1.7f * windTo, 0.5f, 0.8f);
      else gale.add(ear, now, windTo, rnd);
      if (tape.has(RAIN)) bed(RAIN, 1.5f * rainTo, 0.5f, 1.2f);
      else shower.add(ear, now, rainTo, rnd);
      if (tape.has(FIRE)) bed(FIRE, 1.8f * fireTo, firePlace, 2.5f);
      else flames.add(ear, now, fireTo, firePlace, rnd);
      if (tape.has(LEAVES)) bed(LEAVES, 1.3f * rustle, 0.25f + 0.5f * side, 0.7f);
      else leaves.add(ear, now, rustle, side, here.cold, rnd);
      if (tape.has(UNDER)) bed(UNDER, underTo > 0.95f ? 1.2f : 0);
      if (tape.has(FOREST)) bed(FOREST, 0.75f * life * warm * here.day * here.trees * (1 - 0.8f * here.desert), 0.25f + 0.5f * side, 0.5f);
      if (tape.has(SEABIRDS)) bed(SEABIRDS, 0.45f * life * calm * here.day * here.shore, 0.5f, 0.5f);
      if (tape.has(CRICKETS)) {
        bed(CRICKETS, 0.35f * life * warm * dark * (1 - 0.5f * here.shore), 0.35f, 0.5f);
        bed(FROGS, 0.4f * life * warm * dark * std::max(here.jungle, 0.25f * here.trees), 0.65f, 0.5f);
        bed(CICADAS, 0.3f * life * warm * here.day * std::max(here.jungle, 0.35f * here.desert), 0.6f, 0.5f);
      } else night.add(ear, here, now, life, rough, rnd);
      if (tape.has(DIG)) bed(DIG, 1.6f * digTo, 0.5f, 8);
      ping.add(ear);
      storm.add(ear, now);
      ground.add(ear, now, tape.has(DIG) ? 0 : digTo, rnd);
      synth::Ear hard;  // the short loud sounds, which come back from the land
      stone.add(hard, now);
      blast.add(hard, now);
      blow.add(hard, now);
      anvil.add(hard, now);
      quench.add(hard, now);
      animals.add(hard, now);
      ear.l += hard.l;
      ear.r += hard.r;
      const float back = (tape.has(BIRD) || tape.has(FOREST) ? 0 : birds.add(ear, here, now, life, rough, rnd)) + steps.add(ear, rnd) +
                         trunk.add(ear, now, rnd) + tape.add(ear) + 0.35f * (hard.l + hard.r);
      echo.add(ear, back, here.echo);
      ears.change(ear, underTo);
      to[2 * i] = ear.l;
      to[2 * i + 1] = ear.r;
    }
  }

private:
  void feed() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    _mm_setcsr(_mm_getcsr() | 0x8040);  // numbers next to nothing are nothing: the tail of the echo took five times the work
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
    using namespace real;
    auto play = [&](Group g, float loud, float lo, float hi, float pan = 0.5f, float open = 1) {
      if (!tape.has(g)) return false;
      tape.play(g, loud, pan, rnd.between(lo, hi), rnd, open);
      return true;
    };
    const float about = rnd.between(0.38f, 0.62f);
    if (float e = rock.exchange(0); e > 0) {
      // big pieces are deep and slow, small ones follow
      if (play(ROCK, 0.85f * e, 0.62f, 0.85f, about)) play(ROCK, 0.45f * e, 1.0f, 1.35f, 1 - about);
      else stone.burst(0.75f * e, rnd.between(0.75f, 1.15f), rnd);
    }
    if (float e = ice.exchange(0); e > 0) {
      if (play(ICE, 0.85f * e, 0.70f, 1.05f, about)) {
        if (e > 0.6f) play(ICE, 0.5f * e, 0.45f, 0.60f, 1 - about);
      } else {
        stone.burst(0.6f * e, 1.9f, rnd);
        ping.crack(e);
      }
    }
    if (float e = boom.exchange(0); e > 0) {
      // the gun of the recording is small: slower it is large. Under it the push of air no microphone took
      if (play(BLAST, 0.95f * e, 0.42f, 0.55f, 0.5f, 0.4f + 0.6f * e)) {
        play(BLASTFAR, 0.9f * e, 0.55f, 0.75f, about);
        if (e > 0.35f) play(ROCK, 0.25f * e, 0.8f, 1.1f, about, 0.5f);
        blast.go(0.35f * e);
      } else {
        blast.go(e);
        ground.debris(0.35f * e);
      }
    }
    if (float e = thud.exchange(0); e > 0 && !play(STEP_EARTH, 0.9f * e, 0.50f, 0.70f, about)) blow.go(e);
    if (float e = splash.exchange(0); e > 0) {
      const bool big = e > 0.35f;
      if (!play(big ? SPLASH : PLOP, std::min(1.f, big ? e : 1.8f * e), 0.85f, 1.15f, about))
        water.hit(std::min(e, 1.f), rnd.between(0.35f, 0.65f));
    }
    // gravel, grass and moss are silent underfoot: neither the made nor the recorded steps sounded right
    const bool quiet = !stepWet && (stepOn == synth::Steps::GRAVEL || stepOn == synth::Steps::GRASS);
    if (float e = step.exchange(0); e > 0 && !quiet) {
      // sand gives way like snow, only softer; rock and ice are hard ground
      static constexpr struct {
        Group g;
        float loud, pitch, open;
      } ON[synth::Steps::KINDS] = { { STEP_SNOW, 0.32f, 0.80f, 0.55f }, { STEP_EARTH, 0.50f, 1.05f, 0.8f },
                                    { STEP_GRASS, 0.50f, 1, 1 },        { STEP_GRAVEL, 0.55f, 1, 1 },
                                    { STEP_SNOW, 0.60f, 1, 1 },         { STEP_EARTH, 0.50f, 1.35f, 1 },
                                    { STEP_WOOD, 0.60f, 1, 1 },         { STEP_WOOD, 0.40f, 1.30f, 0.8f } };
      const auto& o = ON[stepOn];
      const float foot = stepLeft ? 0.42f : 0.58f;
      if (stepWet ? play(STEP_WET, 0.8f * e, 0.92f, 1.08f, foot) : play(o.g, o.loud * e * 1.6f, 0.94f * o.pitch, 1.06f * o.pitch, foot, o.open)) {
      } else if (!stepWet) steps.step(e, (synth::Steps::On)stepOn.load(), stepLeft);
      else {
        ground.step(e, true);
        water.hit(0.10f * e, 0.5f);
        water.drip(4);
      }
    }
    if (float e = hoof.exchange(0); e > 0) animals.hoof(e);
    if (float e = call.exchange(0); e > 0) animals.call(e, callKind, callPan);
    if (float e = chop.exchange(0); e > 0 && !play(AXE, 0.8f * e, 0.92f, 1.08f, about)) blow.go(e);
    if (float e = creak.exchange(0); e > 0 && !play(CREAK, 0.9f * e, 0.80f, 1.05f, about)) trunk.start(e);
    if (float e = clang.exchange(0); e > 0) anvil.go(e, rnd);
    if (float e = hiss.exchange(0); e > 0) quench.go(e);
    if (float e = thunder.exchange(0); e > 0 && !play(THUNDER, 0.95f * e, 0.80f, 1.0f, about, 0.35f + 0.65f * e)) storm.strike(e, rnd);
  }

  // single calls over the beds: a blackbird by day, an owl by night
  void sing(const synth::Place& p, float life, float rough, int samples) {
    // the ice of a lake calls as it tightens
    if ((nextIce -= samples / float(RATE)) < 0) {
      nextIce = rnd.between(8, 26);
      if (p.cold > 0.5f && tape.has(real::LAKE) && !tape.sounding(real::LAKE))
        tape.play(real::LAKE, life * p.cold * (1 - 0.7f * rough) * rnd.between(0.12f, 0.34f), rnd.between(0.15f, 0.85f), rnd.between(0.9f, 1.05f), rnd, 0.8f);
    }
    if ((nextCall -= samples / float(RATE)) > 0) return;
    const bool night = p.day < 0.25f;
    nextCall = night ? rnd.between(9, 30) : rnd.between(4, 15);
    const float much = life * p.trees * (1 - rough) * (1 - 0.8f * p.cold) * (1 - 0.9f * p.desert), near_ = rnd();
    if (much < 0.05f) return;
    const real::Group g = night ? real::OWL : real::BIRD;
    if (tape.has(g) && !tape.sounding(g))
      tape.play(g, much * (0.08f + 0.30f * near_ * near_), rnd.between(0.1f, 0.9f), rnd.between(0.94f, 1.06f), rnd, 0.35f + 0.65f * near_);
  }

  float nextCall = 3, nextIce = 6;
  real::Player tape;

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
  synth::Anvil anvil;
  synth::Quench quench;
  synth::Animals animals;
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
