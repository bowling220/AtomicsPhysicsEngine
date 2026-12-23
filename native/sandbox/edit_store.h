// Sparse edits kept as flat records in metric, double-precision planet coordinates.
// There are no chunks and no integer cell coordinates. Each record keeps its full double coordinates (unit direction n
// plus height over sea); records are never snapped to a grid. A fixed 0.25 m quantization step is used only to build
// the hash lookup key for duplicate detection. It is not used as a position, a stored value, or a matching tolerance.
#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "adapter.h"
#include "material.h"

namespace sandbox {

constexpr double LookupStep = 0.25;  // metres; hash key quantum only, never stored in a record
constexpr double DuplicateTolerance = 0.02;  // metres; records closer than this are duplicates

enum class EditKind : uint8_t { Removed = 0, Deposited = 1 };

// Only loose or falling logs use the 224 live physics body slots in native/beach/beach.h.
// A placed or snapped log settles into a Static record here, so building a house never uses a body slot.
enum class LogState : uint8_t { Loose = 0, Static = 1 };

// One change to bulk terrain or water at a point. The full double anchor (direction n + height over sea) is kept.
// amount is cubic metres of loose material (water: volume).
struct BulkEdit {
  uint64_t id = 0;
  uint8_t body = 0;
  PlanetAnchor anchor;
  Material material = Material::None;
  double amount = 0;
  EditKind kind = EditKind::Deposited;
  uint32_t revision = 0;
};

// A log segment cut from a tree. Both endpoints are planet-space anchors in double precision (unit direction n +
// height over sea), and length and radius are stored as full doubles on the same record. Loose or falling logs use
// the 224 live physics body slots in native/beach/beach.h; placed or snapped logs are Static records with no body slot.
struct LogRecord {
  uint64_t id = 0;
  uint8_t body = 0;
  PlanetAnchor a, b;
  double length = 0;
  double radius = 0;
  LogState state = LogState::Static;
  uint32_t revision = 0;
};

// One planet-anchored excavation node: a unit direction plus depth below the surface and a radius, all in full
// double precision. Underground shafts can be queried with these records without changing the surface heightfield.
struct ExcavationRecord {
  uint64_t id = 0;
  uint8_t body = 0;
  double nx = 0, ny = 0, nz = 0;
  double depth = 0;   // metres below the local surface
  double radius = 0;  // metres
  uint32_t revision = 0;
};

// Hash bucket key only: anchor direction scaled to metres and quantized by LookupStep. It is not stored in a record.
struct LookupKey {
  int64_t x = 0, y = 0, z = 0;
  bool operator==(const LookupKey& o) const = default;
};

struct LookupKeyHash {
  std::size_t operator()(const LookupKey& k) const noexcept;
};

// Pointers returned by the find methods stay valid until the next change to the same store. Each change can move
// records in their bucket, so do not keep a pointer across add or remove calls.
class EditStore {
 public:
  // Adds a bulk edit. Returns false (and changes nothing) if the material is not bulk, the amount is not positive, the
  // anchor is not finite, or another bulk edit of the same body lies within DuplicateTolerance of the anchor.
  // On success, edit.id and edit.revision are set. The world adapter must match the body.
  bool addBulk(const WorldAdapter& world, BulkEdit& edit);
  const BulkEdit* findBulkNear(const WorldAdapter& world, const PlanetAnchor& anchor, double tolerance = DuplicateTolerance) const;
  bool removeBulk(uint64_t id);
  std::size_t bulkCount() const { return bulkCount_; }

  // Adds a log record. Returns false (and changes nothing) if endpoints or sizes are not valid, or if another log of
  // the same body has a middle within DuplicateTolerance of this log's middle. On success, log.id and log.revision
  // are set. The world adapter must match the body.
  bool addLog(const WorldAdapter& world, LogRecord& log);
  double distanceToLog(const WorldAdapter& world, const LogRecord& log, const PlanetAnchor& anchor) const;
  const LogRecord* findLogNear(const WorldAdapter& world, const PlanetAnchor& anchor,
                               double tolerance = DuplicateTolerance) const;
  bool removeLog(uint64_t id);
  std::size_t logCount() const { return logCount_; }

  // Adds an excavation node. Returns false (and changes nothing) if the direction is zero, depth or radius is not
  // finite, radius is not positive, or another node of the same body lies within DuplicateTolerance of it.
  // The probe record in findExcavationNear uses nx, ny, nz and depth; id, body and radius are ignored there.
  bool addExcavation(const WorldAdapter& world, ExcavationRecord& node);
  const ExcavationRecord* findExcavationNear(const WorldAdapter& world, const ExcavationRecord& probe,
                                             double tolerance = DuplicateTolerance) const;
  bool removeExcavation(uint64_t id);
  std::size_t excavationCount() const { return excavationCount_; }

 private:
  std::unordered_map<LookupKey, std::vector<BulkEdit>, LookupKeyHash> bulk_;
  std::unordered_map<LookupKey, std::vector<LogRecord>, LookupKeyHash> logs_;
  std::unordered_map<LookupKey, std::vector<ExcavationRecord>, LookupKeyHash> excavations_;
  std::unordered_map<uint64_t, LookupKey> bulkKeyOf_, logKeyOf_, excavationKeyOf_;
  uint64_t nextId_ = 0;
  uint32_t revision_ = 0;
  std::size_t bulkCount_ = 0, logCount_ = 0, excavationCount_ = 0;
};

}  // namespace sandbox
