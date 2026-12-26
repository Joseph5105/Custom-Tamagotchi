#include "anim.h"
#include <iterator>
#include "sprites.h"

// Feed (assets/storyboard-feed.png): the fish falls into the open mouth by 550 ms, and the kitten
// bites it and chews twice. Then the bones drop beside it, and it hops with a heart.
constexpr Key FISH_FALLS[] = {{0, 0, -106}, {550, 0, 0, Ease::Fall}};
constexpr Key FISH_HELD[] = {{650, 18, 0}};
constexpr Key BONES_DROP[] = {{1050, -36, -20}, {1200, -36, 1, Ease::Fall}};
constexpr Key HEART_RISES[] = {{1100, 43, 15}, {1400, 43, -3, Ease::Settle}};

constexpr Track FEED_TRACKS[] = {
  {Prop::Fish,       Anchor::Mouth, 0,    650,  FISH_FALLS,  std::size(FISH_FALLS)},
  {Prop::FishBitten, Anchor::Mouth, 650,  1000, FISH_HELD,   std::size(FISH_HELD)},
  {Prop::Bones,      Anchor::Floor, 1050, 1500, BONES_DROP,  std::size(BONES_DROP)},
  {Prop::Heart,      Anchor::Head,  1100, 1500, HEART_RISES, std::size(HEART_RISES)},
};

constexpr Beat FEED_BEATS[] = {
  {350, Face::MouthOpen}, {650, Face::Normal}, {850, Face::MouthOpen}, {1000, Face::Normal},
  {1100, Face::Happy, 0, -12}, {1300, Face::Happy},
};

constexpr Scene FEED = {"feed", 1500, FEED_TRACKS, std::size(FEED_TRACKS), FEED_BEATS, std::size(FEED_BEATS)};

// Snack (web only): a cookie falls into the open mouth by 400 ms, one chew, happy eyes.
constexpr Key COOKIE_FALLS[] = {{0, 0, -100}, {400, 0, 0, Ease::Fall}};

constexpr Track SNACK_TRACKS[] = {
  {Prop::Cookie, Anchor::Mouth, 0, 450, COOKIE_FALLS, std::size(COOKIE_FALLS)},
};

constexpr Beat SNACK_BEATS[] = {
  {250, Face::MouthOpen}, {450, Face::Normal}, {600, Face::MouthOpen}, {700, Face::Normal},
  {750, Face::Happy, 0, -8}, {900, Face::Happy},
};

constexpr Scene SNACK = {"snack", 1000, SNACK_TRACKS, std::size(SNACK_TRACKS), SNACK_BEATS, std::size(SNACK_BEATS)};

// Play (assets/storyboard-play.png): the ball flies in from the lower right and the kitten jumps
// to catch it over its head at 600 ms. It bats the ball off the left edge, and a heart rises.
constexpr Key BALL_FLIES[] = {
  {0, 57, 70}, {300, 36, -4, Ease::Settle}, {600, 0, -22, Ease::Settle},  // thrown, caught
  {750, 0, -22}, {950, -57, 20}, {1300, -30, 60, Ease::Fall},             // held, batted, bounced
};
constexpr Key SPARKLE_AT_CATCH[] = {{600, 22, -22}};
constexpr Key HEART_RISES_PLAY[] = {{1000, 40, 10}, {1400, 40, -12, Ease::Settle}};

constexpr Track PLAY_TRACKS[] = {
  {Prop::Ball,    Anchor::Head, 0,    1500, BALL_FLIES,       std::size(BALL_FLIES)},
  {Prop::Sparkle, Anchor::Head, 600,  850,  SPARKLE_AT_CATCH, std::size(SPARKLE_AT_CATCH)},
  {Prop::Heart,   Anchor::Head, 1000, 1500, HEART_RISES_PLAY, std::size(HEART_RISES_PLAY)},
};

constexpr Beat PLAY_BEATS[] = {
  {350, Face::Normal, 0, 4}, {450, Face::Normal, 0, -12}, {600, Face::Happy, 0, -12},  // crouch, jump, catch
  {750, Face::Normal}, {800, Face::Normal, -4, 0}, {950, Face::Happy},                // land, bat, happy
};

constexpr Scene PLAY = {"play", 1500, PLAY_TRACKS, std::size(PLAY_TRACKS), PLAY_BEATS, std::size(PLAY_BEATS)};

// Clean: bubbles rise while the sponge wipes across the kitten, left to right, by 950 ms. Eyes shut.
constexpr Key BUBBLE_1[] = {{0, -40, -10}, {700, -44, -90, Ease::Settle}};
constexpr Key BUBBLE_2[] = {{150, 38, -20}, {850, 42, -110, Ease::Settle}};
constexpr Key BUBBLE_3[] = {{300, -20, -5}, {1000, -24, -70, Ease::Settle}};
constexpr Key SPONGE_WIPES[] = {{250, -51, 0}, {500, -17, 16}, {750, 17, 0}, {950, 51, 16}};
constexpr Key SPARKLE_CLEAN[] = {{1150, -30, 0}};

constexpr Track CLEAN_TRACKS[] = {
  {Prop::Bubble,  Anchor::Floor, 0,    700,  BUBBLE_1,      std::size(BUBBLE_1)},
  {Prop::Bubble,  Anchor::Floor, 150,  850,  BUBBLE_2,      std::size(BUBBLE_2)},
  {Prop::Bubble,  Anchor::Floor, 300,  1000, BUBBLE_3,      std::size(BUBBLE_3)},
  {Prop::Sponge,  Anchor::Mouth, 250,  1150, SPONGE_WIPES,  std::size(SPONGE_WIPES)},
  {Prop::Sparkle, Anchor::Head,  1150, 1500, SPARKLE_CLEAN, std::size(SPARKLE_CLEAN)},
};

constexpr Beat CLEAN_BEATS[] = {{0, Face::Shut}, {1150, Face::Happy, 0, -8}, {1300, Face::Happy}};

constexpr Scene CLEAN = {"clean", 1500, CLEAN_TRACKS, std::size(CLEAN_TRACKS), CLEAN_BEATS, std::size(CLEAN_BEATS)};

// Sleep: the screen darkens in three steps by 900 ms as the moon slides in, the eyes close, and Zz rises.
constexpr Key MOON_SLIDES_IN[] = {{0, 10, 30}, {700, 34, 30, Ease::Settle}};
constexpr Key ZZ_RISES[] = {{600, 24, 10}, {1200, 30, -14, Ease::Settle}};

constexpr Track SLEEP_TRACKS[] = {
  {Prop::Moon, Anchor::Screen, 0,   1200, MOON_SLIDES_IN, std::size(MOON_SLIDES_IN)},
  {Prop::Zz,   Anchor::Head,   600, 1200, ZZ_RISES,       std::size(ZZ_RISES)},
};

constexpr Beat SLEEP_BEATS[] = {
  {0, Face::Normal, 0, 0, 0}, {300, Face::Shut, 0, 0, 1}, {600, Face::Shut, 0, 2, 2}, {900, Face::Shut, 0, 2, 3},
};

constexpr Scene SLEEP = {"sleep", 1200, SLEEP_TRACKS, std::size(SLEEP_TRACKS), SLEEP_BEATS, std::size(SLEEP_BEATS)};

// Wake: the screen brightens in three steps as the sun rises. The kitten squashes down, then springs up.
constexpr Key SUN_RISES[] = {{0, 104, 60}, {900, 104, 26, Ease::Settle}};

constexpr Track WAKE_TRACKS[] = {
  {Prop::Sun, Anchor::Screen, 0, 1200, SUN_RISES, std::size(SUN_RISES)},
};

constexpr Beat WAKE_BEATS[] = {
  {0, Face::Shut, 0, 2, 3}, {300, Face::Shut, 0, 6, 2}, {550, Face::Normal, 0, -10, 1}, {750, Face::Happy, 0, 0, 0},
};

constexpr Scene WAKE = {"wake", 1200, WAKE_TRACKS, std::size(WAKE_TRACKS), WAKE_BEATS, std::size(WAKE_BEATS)};

// Medicine: a pill drops into the mouth by 400 ms. A sour face, then happy eyes and green plus signs.
constexpr Key PILL_FALLS[] = {{0, 0, -90}, {400, 0, 0, Ease::Fall}};
constexpr Key PLUS_LEFT[] = {{800, -30, 6}, {1200, -34, -14, Ease::Settle}};
constexpr Key PLUS_RIGHT[] = {{850, 32, 0}, {1200, 36, -20, Ease::Settle}};

constexpr Track MEDICINE_TRACKS[] = {
  {Prop::Pill, Anchor::Mouth, 0,   450,  PILL_FALLS, std::size(PILL_FALLS)},
  {Prop::Plus, Anchor::Head,  800, 1200, PLUS_LEFT,  std::size(PLUS_LEFT)},
  {Prop::Plus, Anchor::Head,  850, 1200, PLUS_RIGHT, std::size(PLUS_RIGHT)},
};

constexpr Beat MEDICINE_BEATS[] = {
  {250, Face::MouthOpen}, {450, Face::Sour}, {800, Face::Happy, 0, -8}, {950, Face::Happy},
};

constexpr Scene MEDICINE = {"medicine", 1200, MEDICINE_TRACKS, std::size(MEDICINE_TRACKS), MEDICINE_BEATS,
                            std::size(MEDICINE_BEATS)};

// Refused, for any action: a red X over the head while the kitten shakes it.
constexpr Key CROSS_OVER_HEAD[] = {{0, 0, -14}};

constexpr Track REFUSED_TRACKS[] = {
  {Prop::Cross, Anchor::Head, 0, 600, CROSS_OVER_HEAD, std::size(CROSS_OVER_HEAD)},
};

constexpr Beat REFUSED_BEATS[] = {
  {0, Face::Normal, -4, 0}, {100, Face::Normal, 4, 0}, {200, Face::Normal, -4, 0},
  {300, Face::Normal, 4, 0}, {400, Face::Normal, -4, 0}, {500, Face::Normal},
};

constexpr Scene REFUSED = {"refused", 600, REFUSED_TRACKS, std::size(REFUSED_TRACKS), REFUSED_BEATS,
                           std::size(REFUSED_BEATS)};

constexpr const Scene* ACTION_SCENES[] = {  // in Action order
  &FEED, &SNACK, &PLAY, &CLEAN, &SLEEP, &WAKE, &MEDICINE};
static_assert(std::size(ACTION_SCENES) == static_cast<int>(Action::Medicine) + 1, "one scene per Action");

constexpr bool shows(const Track& track, uint32_t t) { return track.fromMs <= t && t < track.toMs; }

constexpr const Scene* ALL_SCENES[] = {&FEED, &SNACK, &PLAY, &CLEAN, &SLEEP, &WAKE, &MEDICINE, &REFUSED};

constexpr bool fitPose() {
  for (const Scene* s : ALL_SCENES) {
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
  if (track.anchor == Anchor::Screen) return {track.prop, x, y};
  const int16_t anchorY = track.anchor == Anchor::Mouth ? at.mouthY
                          : track.anchor == Anchor::Head ? at.headY : at.floorY;
  return {track.prop, int16_t(at.mouthX + x), int16_t(anchorY + y)};
}

Pose sceneAt(const Scene& s, uint32_t tMs, const Anchors& at) {
  const uint32_t t = tMs < s.ms ? tMs : s.ms - 1;
  Pose pose = {};
  pose.dim = DIM_REST;
  for (int i = 0; i < s.nBeats && s.beats[i].atMs <= t; i++) {
    pose.face = s.beats[i].face;
    pose.dx = s.beats[i].dx;
    pose.dy = s.beats[i].dy;
    pose.dim = s.beats[i].dim;
  }
  for (int i = 0; i < s.nTracks; i++) {
    if (shows(s.tracks[i], t)) pose.props[pose.nProps++] = place(s.tracks[i], t, at);
  }
  return pose;
}

const Scene& actionScene(Action a) { return *ACTION_SCENES[static_cast<uint8_t>(a)]; }

// Its length is no clip's: pet_screen plays it while voicePlaying() says so.
constexpr Scene TALK = {"talk", UINT16_MAX, nullptr, 0, nullptr, 0};

Face talkFace(uint16_t level) { return level >= TALK_LOUD ? Face::MouthOpen : Face::Normal; }

Anchors kittenAnchors(uint8_t scale) {
  const int left = (SCREEN_W - CAT_W * scale) / 2;
  const int top = PET_BOTTOM - CAT_H * scale;
  return {int16_t(left + CAT_MOUTH_X * scale), int16_t(top + CAT_MOUTH_Y * scale), int16_t(top), PET_BOTTOM};
}
