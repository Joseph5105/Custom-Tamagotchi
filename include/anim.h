#pragma once
#include <stdint.h>
#include "pet.h"

// Action scenes (ARCHITECTURE.md section 13): plain C++ with no M5Unified, so it runs in
// pio test -e native. A scene is data, and sceneAt() samples it.

// The pet screen's layout: every form stands on PET_BOTTOM, centered across the screen.
constexpr int SCREEN_W = 135;
constexpr int PET_BOTTOM = 196;
constexpr int PROP_FLOOR = 202;  // every prop stays above this line: the action bar's top, over the poops

enum class Prop : uint8_t { Fish, FishBitten, Bones, Heart, Cookie, Ball, Sparkle, Bubble, Sponge, Moon, Zz,
                           Sun, Pill, Plus, Cross };
enum class Face : uint8_t { Normal, MouthOpen, Happy, Sour, Shut };  // Shut is the blink's closed eyes
enum class Ease : uint8_t { Linear, Fall, Settle };  // Fall speeds up like gravity. Settle slows to a stop
enum class Anchor : uint8_t { Mouth, Head, Floor, Screen };  // where a track's (0, 0) is for this form

// How dark the screen is: 0 is the day's background, DIM_MAX the night's. DIM_REST, the default,
// is the pet's own light, dark while it sleeps. Sleep and Wake step between the two.
constexpr uint8_t DIM_MAX = 3;
constexpr uint8_t DIM_REST = 0xFF;

struct Key   { uint16_t atMs; int16_t x, y; Ease ease; };  // the prop is at (x, y) at atMs
struct Track { Prop prop; Anchor anchor; uint16_t fromMs, toMs; const Key* keys; uint8_t nKeys; };
struct Beat  { uint16_t atMs; Face face; int8_t dx, dy; uint8_t dim = DIM_REST; };  // the kitten from atMs on
struct Scene { const char* name; uint16_t ms; const Track* tracks; uint8_t nTracks;
               const Beat* beats; uint8_t nBeats; };

// Screen points for the pet's form. Head and Floor sit on the mouth's x, the kitten's middle.
// A Screen track's (0, 0) is the screen's top left.
struct Anchors { int16_t mouthX, mouthY, headY, floorY; };

constexpr int MAX_PROPS = 4;
struct PropAt { Prop prop; int16_t x, y; };  // (x, y) is the prop's center in screen pixels
struct Pose   { Face face; int8_t dx, dy; uint8_t dim; uint8_t nProps; PropAt props[MAX_PROPS]; };

// What to draw tMs into the scene. Keys and beats are in time order.
// - A track shows while fromMs <= t < toMs, in table order. No scene shows more than MAX_PROPS.
// - Its prop sits at its anchor plus a point between its keys. Each key's ease shapes the segment
//   that arrives at it. Before the first key the prop is at the first, after the last at the last.
// - The latest beat with atMs <= t gives the face, dx (right), dy (down) and dim: Normal, 0, 0 and
//   DIM_REST before the first.
// - From t = ms on, it holds the pose at ms - 1.
Pose sceneAt(const Scene& s, uint32_t tMs, const Anchors& at);

const Scene& actionScene(Action a);    // the scene an accepted action plays
extern const Scene REFUSED;            // what any refused action plays: a red X and a shake of the head
// Talk (milestone 15b): what the pet does while a voice clip plays, as long as it plays. It has no
// props or beats: the kitten's face follows the clip, talkFace(voiceLevel()), and an egg rocks.
extern const Scene TALK;
// The mouth opens on a block of the clip at least this loud (blockLevel(), a mean magnitude). Clips
// are scaled to a peak of -1 dBFS: speech then runs 1,500 to 8,600 a block, a pause under 800.
constexpr uint16_t TALK_LOUD = 1500;
Face talkFace(uint16_t level);
Anchors kittenAnchors(uint8_t scale);  // the kitten drawn at `scale`, standing on PET_BOTTOM
