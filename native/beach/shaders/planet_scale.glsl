// Planet scale, shared by the processor (planet.h) and the shaders. Change the planet radius here only.
// Plain decimal numbers are double in C++ and float in GLSL.
#ifndef ATOMICS_PLANET_SCALE
#define ATOMICS_PLANET_SCALE
// planet radius (m), and the radius the noise frequencies were made for
#define ATOMICS_PLANET_RADIUS 120000.0
#define ATOMICS_PLANET_REF_RADIUS 120000.0
// the moon does not change
#define ATOMICS_MOON_RADIUS 31700.0
#define ATOMICS_MOON_UP 2200.0
// continents, rivers, coves and climate grow by this factor (1 at the reference radius; 1.5 went with 600000 m)
#define ATOMICS_MACRO_GROWTH 1.0
// all other octaves grow by R / 120000, so their size in metres stays the same
#define ATOMICS_DETAIL_GROWTH (ATOMICS_PLANET_RADIUS / ATOMICS_PLANET_REF_RADIUS)
// chart cells per face of the planet (192 at the reference radius; 960 at 600000 m, so a chart stays about 980 m)
#define ATOMICS_CHART_SQUARES 192.0
#define ATOMICS_CHART_M (ATOMICS_CHART_SQUARES * ATOMICS_DETAIL_GROWTH)
// tree places and farm squares per quarter turn (39000 at the reference radius; 195000 at 600000 m)
#define ATOMICS_WOOD_SQUARES 39000.0
#define ATOMICS_WOOD_M (ATOMICS_WOOD_SQUARES * ATOMICS_DETAIL_GROWTH)
#endif
