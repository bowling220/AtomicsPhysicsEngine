// The dive into whatever you look at: how deep you are, what the keys do meanwhile, the bar that shows the scale, and what is
// written about the place. The world stands still for as long as it lasts. What there is to see is in shaders/dive.frag.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

struct Dive {
  enum Kind { STONE, METAL, WOOD, ICE, SAND, WATER, PLANT, AIR, KINDS };  // as in dive.frag

  static constexpr double PLANCK = 1.616255e-35;  // metres
  static constexpr double DEEPEST = 33.80;  // a voxel one Planck length wide is a tenth of your distance there
  static constexpr double TOP[KINDS] = { 2.35, 4.4, 3.1, 4.4, 2.35, 4.4, 3.0, 8.0 };  // where a dive begins

  bool on = false;
  Kind kind = STONE;
  double depth = 0;  // you are 10^-depth metres from the point you dive at
  double pace = 0;  // powers of ten a second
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
    pace += (want * (unknown ? 2.6 : 0.40) - pace) * (1 - std::exp(-5.0 * dt));
    depth = std::min(depth + pace * dt, DEEPEST);
    if (depth >= DEEPEST) pace = std::min(pace, 0.0);
    if (depth < TOP[kind] - 0.15) on = false;
  }

  bool still() const { return std::fabs(pace) < 0.004; }

  // The bar: a round length that covers between a fiftieth and a fifth of the picture's width. wide: how much of your distance
  // the picture is wide at the point you look at. Gives its share of the width and writes its name
  double bar(double wide, std::string& name) const {
    static const char* const UNIT[] = { "METER",      "MILLIMETER", "MICROMETER", "NANOMETER", "PICOMETER",
                                        "FEMTOMETER", "ATTOMETER",  "ZEPTOMETER", "YOCTOMETER" };
    const double seen = std::pow(10.0, -depth) * wide;  // metres from left to right
    char t[80];
    if (depth > 26) {  // no unit has a name down there but this one
      const double n = std::max(0.0, std::floor(std::log10(0.2 * seen / PLANCK)));
      if (n < 1) snprintf(t, sizeof t, "1 PLANCK LENGTH = 1.6e-35 METERS");
      else snprintf(t, sizeof t, "%.0e PLANCK LENGTHS", std::pow(10.0, n));
      name = t;
      return std::pow(10.0, n) * PLANCK / seen;
    }
    const int power = (int)std::floor(std::log10(0.2 * seen)), unit = std::clamp((int)std::ceil(-power / 3.0), 0, 8);
    const double n = std::pow(10.0, power + 3 * unit);
    snprintf(t, sizeof t, "%.3g %s%s", n, UNIT[unit], n > 1.5 || n < 0.9 ? "S" : "");
    name = t;
    return std::pow(10.0, power) / seen;
  }

  const char* where() const {
    static constexpr const char* SKIN[KINDS] = { "Grains of quartz, feldspar and mica",
                                                 "Scratches in the metal",
                                                 "The hollow fibres of wood",
                                                 "Ice",
                                                 "Grains of sand",
                                                 "Life in a drop: bacteria, algae and diatoms",
                                                 "The skin of a leaf, and the pores it breathes through",
                                                 "" };
    static constexpr const char* CLOSER[KINDS] = { "The broken face of one grain",
                                                   "The surface of the metal",
                                                   "The wall of one fibre",
                                                   "Ice, closer",
                                                   "The worn face of one grain",
                                                   "Between them: water, and the skin of the water",
                                                   "",
                                                   "" };
    static constexpr const char* MOLECULES[KINDS] = { "A crystal: silicon and oxygen",
                                                      "Atoms of metal, packed as close as they go",
                                                      "Chains of cellulose. Every ball is an atom",
                                                      "Oxygen and hydrogen, frozen in place",
                                                      "A crystal: silicon and oxygen",
                                                      "Molecules of water, always on the move",
                                                      "Folded proteins. Every ball is an atom",
                                                      "Air: nitrogen, some oxygen, and nothing between them" };
    static constexpr const char* NUCLEUS[KINDS] = {
      "The nucleus of silicon: 14 protons, 14 neutrons", "The nucleus of aluminium: 13 protons, 14 neutrons",
      "The nucleus of carbon: 6 protons, 6 neutrons",    "The nucleus of oxygen: 8 protons, 8 neutrons",
      "The nucleus of silicon: 14 protons, 14 neutrons", "The nucleus of oxygen: 8 protons, 8 neutrons",
      "The nucleus of carbon: 6 protons, 6 neutrons",    "The nucleus of nitrogen: 7 protons, 7 neutrons"
    };
    if (kind == PLANT && depth > 4.75 && depth < 7.5)
      return depth < 6.35 ? "Inside one cell: the green bodies that catch the light"
                          : "Stacked discs, where light, water and air become sugar";
    const bool chains = kind == WOOD || kind == PLANT;
    if (depth < (kind == STONE || kind == SAND ? 4.2
                 : kind == WATER               ? 6.4
                                               : 5.3) &&
            kind != AIR && kind != PLANT ||
        depth <= 4.75 && kind == PLANT)
      return SKIN[kind];
    if (depth < (kind == WOOD ? 7.6 : 8.6) && kind != AIR && kind != PLANT) return CLOSER[kind];
    if (depth < (chains ? 9.65 : 9.75)) return MOLECULES[kind];
    if (depth < 11.3) return "One atom: where its electrons may be";
    if (depth < 13.75) return "Inside the atom: almost nothing, and the nucleus far below";
    if (depth < 15.0) return NUCLEUS[kind];
    if (depth < 17.6) return "Inside a proton: three quarks and what holds them";
    if (depth < 33.0) return "Nobody knows what is here. The cubes are only a scale";
    return "Voxels of one Planck length. Nobody has seen this: a guess at what space is made of";
  }
};
