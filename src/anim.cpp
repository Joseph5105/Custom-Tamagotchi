#include "anim.h"
#include <iterator>
#include "sprites.h"

// Feed (assets/storyboard-feed.png): the fish falls into the open mouth by 550 ms, and the kitten
// bites it and chews twice. Then the bones drop beside it, and it hops with a heart.
constexpr Key FISH_FALLS[] = {{0, 0, -106}, {550, 0, 0, Ease::Fall}};
constexpr Key FISH_HELD[] = {{650, 22, 0}};
constexpr Key BONES_DROP[] = {{1050, -36, -20}, {1200, -36, 13, Ease::Fall}};
constexpr Key HEART_RISES[] = {{1100, 43, 15}, {1400, 43, -3, Ease::Settle}};

constexpr Track FEED_TRACKS[] = {
  {Prop::Fish,       Anchor::Mouth, 0,    650,  FISH_FALLS,  std::size(FISH_FALLS)},
  {Prop::FishBitten, Anchor::Mouth, 650,  1000, FISH_HELD,   std::size(FISH_HELD)},
  {Prop::Bones,      Anchor::Floor, 1050, 1500, BONES_DROP,  std::size(BONES_DROP)},
  {Prop::Heart,      Anchor::Head,  1100, 1500, HEART_RISES, std::size(HEART_RISES)},
};

constexpr Beat FEED_BEATS[] = {
  {350, Face::MouthOpen}, {650, Face::Normal}, {850, Face::MouthOpen}, {1000, Face::Normal},
  {1100, Face::Happy, -12}, {1300, Face::Happy},
};

constexpr Scene FEED = {"feed", 1500, FEED_TRACKS, std::size(FEED_TRACKS), FEED_BEATS, std::size(FEED_BEATS)};

constexpr const Scene* ACTION_SCENES[] = {  // in Action order
  &FEED, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
static_assert(std::size(ACTION_SCENES) == static_cast<int>(Action::Medicine) + 1, "one scene per Action");

constexpr bool shows(const Track& track, uint32_t t) { return track.fromMs <= t && t < track.toMs; }

constexpr bool fitPose() {
  for (const Scene* s : ACTION_SCENES) {
    if (!s) continue;
    for (uint32_t t = 0; t < s->ms; t++) {
      int n = 0;
      for (int i = 0; i < s->nTracks; i++) n += shows(s->tracks[i], t);
      if (n > MAX_PROPS) return false;
    }
  }
  return true;
}
static_assert(fitPose(), "no scene shows more than MAX_PROPS props at once");

// `from` moved toward `to`, `in` ms into a segment of `len` ms
static int16_t between(int16_t from, int16_t to, int64_t in, int64_t len, Ease ease) {
  const int64_t d = to - from;
  if (ease == Ease::Fall) return from + d * in * in / (len * len);
  if (ease == Ease::Settle) return from + d * (len * len - (len - in) * (len - in)) / (len * len);
  return from + d * in / len;
}

static PropAt place(const Track& track, uint32_t t, const Anchors& at) {
  const Key* k = track.keys;
  const Key* last = k + track.nKeys - 1;
  while (k < last && k[1].atMs <= t) k++;
  int16_t x = k->x, y = k->y;
  if (k < last && t > k->atMs) {
    const Key& next = k[1];
    x = between(k->x, next.x, t - k->atMs, next.atMs - k->atMs, next.ease);
    y = between(k->y, next.y, t - k->atMs, next.atMs - k->atMs, next.ease);
  }
  const int16_t anchorY = track.anchor == Anchor::Mouth ? at.mouthY
                          : track.anchor == Anchor::Head ? at.headY : at.floorY;
  return {track.prop, int16_t(at.mouthX + x), int16_t(anchorY + y)};
}

Pose sceneAt(const Scene& s, uint32_t tMs, const Anchors& at) {
  const uint32_t t = tMs < s.ms ? tMs : s.ms - 1;
  Pose pose = {};
  for (int i = 0; i < s.nBeats && s.beats[i].atMs <= t; i++) {
    pose.face = s.beats[i].face;
    pose.dy = s.beats[i].dy;
  }
  for (int i = 0; i < s.nTracks; i++) {
    if (shows(s.tracks[i], t)) pose.props[pose.nProps++] = place(s.tracks[i], t, at);
  }
  return pose;
}

const Scene* actionScene(Action a) { return ACTION_SCENES[static_cast<uint8_t>(a)]; }

Anchors kittenAnchors(uint8_t scale) {
  const int left = (SCREEN_W - CAT_W * scale) / 2;
  const int top = PET_BOTTOM - CAT_H * scale;
  return {int16_t(left + CAT_MOUTH_X * scale), int16_t(top + CAT_MOUTH_Y * scale), int16_t(top), PET_BOTTOM};
}
