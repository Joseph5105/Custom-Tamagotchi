#pragma once
#include <stdint.h>
#include "pet.h"

// Action scenes (ARCHITECTURE.md section 13): plain C++ with no M5Unified, so it runs in
// pio test -e native. A scene is data, and sceneAt() samples it.

// The pet screen's layout: every form stands on PET_BOTTOM, centered across the screen.
constexpr int SCREEN_W = 135;
constexpr int PET_BOTTOM = 196;

enum class Prop : uint8_t { Fish, FishBitten, Bones, Heart };
enum class Face : uint8_t { Normal, MouthOpen, Happy };
enum class Ease : uint8_t { Linear, Fall, Settle };  // Fall speeds up like gravity. Settle slows to a stop
enum class Anchor : uint8_t { Mouth, Head, Floor };  // where a track's (0, 0) is for this form

struct Key   { uint16_t atMs; int16_t x, y; Ease ease; };  // the prop is at (x, y) at atMs
struct Track { Prop prop; Anchor anchor; uint16_t fromMs, toMs; const Key* keys; uint8_t nKeys; };
struct Beat  { uint16_t atMs; Face face; int8_t dy; };  // the kitten from atMs on, dy pixels lower
struct Scene { const char* name; uint16_t ms; const Track* tracks; uint8_t nTracks;
               const Beat* beats; uint8_t nBeats; };

// Screen points for the pet's form. Head and Floor sit on the mouth's x, the kitten's middle.
struct Anchors { int16_t mouthX, mouthY, headY, floorY; };

constexpr int MAX_PROPS = 4;
struct PropAt { Prop prop; int16_t x, y; };  // (x, y) is the prop's center in screen pixels
struct Pose   { Face face; int8_t dy; uint8_t nProps; PropAt props[MAX_PROPS]; };

// What to draw tMs into the scene. Keys and beats are in time order.
// - A track shows while fromMs <= t < toMs, in table order. No scene shows more than MAX_PROPS.
// - Its prop sits at its anchor plus a point between its keys. Each key's ease shapes the segment
//   that arrives at it. Before the first key the prop is at the first, after the last at the last.
// - The latest beat with atMs <= t gives the face and dy: Normal and 0 before the first.
// - From t = ms on, it holds the pose at ms - 1.
Pose sceneAt(const Scene& s, uint32_t tMs, const Anchors& at);

const Scene* actionScene(Action a);    // nullptr while the action has no scene: it hops instead
Anchors kittenAnchors(uint8_t scale);  // the kitten drawn at `scale`, standing on PET_BOTTOM
