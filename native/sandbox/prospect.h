// Two-mode ore prospecting on the deterministic geology:
// - densitySearch gives regional ore probability for each ore type; it never gives a disc center.
// - nodeSearch scans one short metric radius and returns relative trace readings for each ore type.
#pragma once

#include <cstdint>

#include "geology.h"

namespace sandbox {

constexpr double MinNodeSearchRadius = 6.0;   // metres
constexpr double MaxNodeSearchRadius = 12.0;  // metres

enum class ReadingTier : uint8_t { None = 0, Trace = 1, Small = 2, Medium = 3, Large = 4 };

struct DensityResult {
  double copper = 0, tin = 0, iron = 0;
  double get(OreType ore) const;
};

struct NodeReadings {
  ReadingTier copper = ReadingTier::None;
  ReadingTier tin = ReadingTier::None;
  ReadingTier iron = ReadingTier::None;
  ReadingTier get(OreType ore) const;
};

// Regional ore probability (0..1) for copper, tin and iron around direction n. It looks at nearby disc fields and
// their host strata, and it returns only probabilities, never a center or depth.
DensityResult densitySearch(const WorldAdapter& world, const D3& n);

// Scans within searchRadiusMeters (6..12 m) of (n, depth) for the disc in the same direction cell.
// Returns false and leaves out unchanged when the radius is outside the allowed range or is not finite.
// On success out has one relative reading per ore type. A reading is None when no disc is within the radius.
bool nodeSearch(const WorldAdapter& world, const D3& n, double depth, double searchRadiusMeters, NodeReadings& out);

const char* readingName(ReadingTier tier);

}  // namespace sandbox
