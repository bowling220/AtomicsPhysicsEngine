// AtomicsVoxelEngine native — world scale. Render voxel size VS (metres) is chosen per map/world;
// physics runs at twice that: particle spacing PS = 2*VS, particle radius PR = VS.
// Small physics tolerances were tuned at VS = 1 cm and scale linearly through SC().
#pragma once
inline double VS = 0.01, PS = 0.02, PR = 0.01, MARGIN = 0.004;
inline void setVoxelSize(double vs) { VS = vs; PS = 2 * vs; PR = vs; MARGIN = 0.4 * vs; }
inline double SC() { return VS / 0.01; }
