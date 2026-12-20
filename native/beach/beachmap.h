// Day at the Beach as a map: what the rest of the engine sees of it. See beachmap.cpp.
#pragma once
#include <string>
#include <cstdio>
#include <array>
#include <vector>

namespace beachmap {
bool loaded(int map);                                                                          // it has been started in this run
bool enter(HWND engineWindow, const std::wstring& docsDir, bool test, std::string& err, int map = 0);   // map 0: Day at the Beach, 1: Mossbrook, 2: the planet. Show it (and start it the first time)
void leave();                                                                              // hide it, stop its clock and its sound
void closing();                                                                           // the engine's window is being closed: stop loading
void resize();                                                                             // the engine's window changed size
bool frame();                                                                              // one frame; false: the player asked for the menu
std::string testSurf(void (*pump)());
std::string testFalls(void (*pump)());     // waterfalls: where the nearest are, and the nearest one seen from all round
std::string testLook(void (*pump)());      // props close up, clouds, mist, moon, mirrors
std::string testPeaks(void (*pump)());     // the mountains: seen from the beach, from their slopes and tops, and dug into
std::string testForce(void (*pump)());     // blasts, towers, rain, the giant wave, pulling the ground, drawing out a ball of water
std::string testSpeed(void (*pump)());
std::string testTerrain(void (*pump)());   // the worn land and the rock formations, before and after, and the ground on both sides alike     // frame rate with real frame times, and what each pass costs
std::string testMenu(void (*pump)());      // every page of the Esc menu, every quality level with its frame rate, clouds from inside and above
std::string testScenery(void (*pump)());   // palms, dunes, fields, woods and coves, seen from the ground
std::string testWeather(void (*pump)(), const wchar_t* only);   // wind, rain, storm, the way to the moon, its ground and its gravity
std::string testPowers(void (*pump)(), const wchar_t* only);    // every power, the water brush, breaking and cutting rock, the sandbox in space, blowing up the moon
std::string testRocks(void (*pump)());     // boulders, and sand dropped on them
std::string testPicture(void (*pump)());   // each way of making the picture, its frame rate and how close it comes to full size
std::string testLand(void (*pump)());
std::string testTrace(void (*pump)());
std::string testGround(void (*pump)());   // takes clumps of ground and water, lets go and throws them, and weighs the ground again; returns a report
std::string testPlanet(void (*pump)(), bool pictures);   // the planet: views from the ground to space, then every tool and material there with the real controls; returns a report
std::string testLoop(void (*pump)(), int rounds);   // pick up, shape, throw, fill a bucket, pour, again and again; returns a report
std::string filmTrailer(void (*pump)(), int map, const wchar_t* only);   // records the trailer shots of this map; only: their numbers, each with a space on both sides
std::string testPlay(void (*pump)());   // cans, editor and shovel, worked by made-up clicks; returns a report
double test(double seconds, const wchar_t* picture, void (*pump)());                       // --beach-shot: simulate, take a picture, milliseconds per frame
}
