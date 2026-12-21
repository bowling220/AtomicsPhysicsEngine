// The dive into whatever you look at: how deep you are, what the keys do meanwhile and what is written about it. The world stands still for as
// long as it lasts. What there is to see is in shaders/dive.frag.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

struct Dive {
  enum Kind { STONE, METAL, WOOD, ICE, SAND, WATER };  // as in dive.frag

  static constexpr double PLANCK = 1.616255e-35;             // metres
  static constexpr double DEEPEST = 33.80;                   // a voxel one Planck length wide is a tenth of your distance there
  static constexpr double TOP[6] = { 2.35, 4.4, 3.1, 4.4, 2.35, 4.4 };  // where a dive begins

  bool on = false;
  Kind kind = STONE;
  double depth = 0;  // you are 10^-depth metres from the point you dive at
  double pace = 0;   // powers of ten a second
  float seconds = 0;

  void begin(Kind k) {
    on = true;
    kind = k;
    depth = TOP[k];
    pace = 0;
    seconds = 0;
  }

  // want: 1 deeper, -1 back out. Past the top you are out again
  void move(float want, float dt) {
    const bool unknown = depth > 18.2 && depth < 32.6;  // nothing is known down there, so it goes by quickly
    seconds += dt;
    pace += (want * (unknown ? 2.6 : 0.55) - pace) * (1 - std::exp(-5.0 * dt));
    depth = std::min(depth + pace * dt, DEEPEST);
    if (depth >= DEEPEST) pace = std::min(pace, 0.0);
    if (depth < TOP[kind] - 0.15) on = false;
  }

  bool still() const { return std::fabs(pace) < 0.004; }

  // how many Planck lengths the edge of a voxel is, as dive.frag works it out
  double lengths() const { return std::exp2(std::max(0.0, std::floor(-5.5 + 115.569 - depth * 3.3219281))); }

  std::string size() const {
    static const char* const UNIT[] = { "m", "mm", "micrometres", "nm", "pm", "fm", "am", "zm", "ym" };
    const double n = lengths(), metres = n * PLANCK;
    const int unit = std::max(0, (int)std::ceil(-std::log10(metres) / 3 - 1e-9));
    char t[90];
    if (n < 1.5) snprintf(t, sizeof t, "One voxel: 1 Planck length, 1.6e-35 m");
    else if (unit > 8) snprintf(t, sizeof t, "One voxel: %.1e m, %.3g Planck lengths", metres, n);
    else snprintf(t, sizeof t, "One voxel: %.3g %s, %.1e Planck lengths", metres * std::pow(1000.0, unit), UNIT[unit], n);
    return t;
  }

  const char* where() const {
    static constexpr const char* FIRST[6] = { "Grains of quartz, feldspar and mica", "Scratches in the metal",
                                              "The hollow fibres of wood", "Ice",
                                              "Grains of sand", "The skin of the water" };
    static constexpr const char* CLOSER[6] = { "The broken face of one grain", "The surface of the metal", "The wall of one fibre",
                                               "Ice, closer", "The worn face of one grain", "The skin of the water, closer" };
    static constexpr const char* LATTICE[6] = { "A crystal: silicon and oxygen", "Atoms of metal, packed as close as they go",
                                                "Carbon and hydrogen", "Oxygen and hydrogen, frozen in place",
                                                "A crystal: silicon and oxygen", "Molecules of water, always on the move" };
    static constexpr const char* NUCLEUS[6] = { "The nucleus of silicon: 14 protons, 14 neutrons",
                                                "The nucleus of aluminium: 13 protons, 14 neutrons",
                                                "The nucleus of carbon: 6 protons, 6 neutrons",
                                                "The nucleus of oxygen: 8 protons, 8 neutrons",
                                                "The nucleus of silicon: 14 protons, 14 neutrons",
                                                "The nucleus of oxygen: 8 protons, 8 neutrons" };
    if (depth < (kind == STONE || kind == SAND ? 4.2 : 5.3)) return FIRST[kind];
    if (depth < 8.75) return CLOSER[kind];
    if (depth < 9.95) return LATTICE[kind];
    if (depth < 11.6) return "One atom: where its electrons may be";
    if (depth < 13.75) return "Inside the atom: almost nothing, and the nucleus far below";
    if (depth < 15.0) return NUCLEUS[kind];
    if (depth < 17.6) return "Inside a proton: three quarks and what holds them";
    if (depth < 33.0) return "Nobody knows what is here. The cubes are only a scale";
    return "The Planck length. Nobody has seen this: a guess at what space is made of";
  }
};
