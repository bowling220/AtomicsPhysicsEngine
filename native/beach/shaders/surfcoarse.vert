#version 460
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_fragment_shading_rate : require
// the same mesh for cards that can shade two pixels at once
#define COARSE
#include "surface_vert.glsl"
