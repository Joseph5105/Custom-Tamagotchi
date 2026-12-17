// Native unit tests for the action scenes (ARCHITECTURE.md section 13): pio test -e native
// The timings the Feed storyboard promises, and the rules every scene keeps on the 135 x 240 screen.
#include <stdint.h>
#include <unity.h>
#include "anim.h"
#include "sprites.h"

void setUp() {}
void tearDown() {}

constexpr int SCREEN_H = 240;
constexpr Action ACTIONS[] = {Action::Feed, Action::Snack, Action::Play, Action::Clean,
                              Action::Sleep, Action::Wake, Action::Medicine};

// The kitten's open mouth on screen, for each size it is drawn at: centered across the
// 135-pixel screen, standing on y = 196, its mouth 16 sprite pixels across and 20 down.
struct Kitten { uint8_t scale; int16_t mouthX, mouthY; };
constexpr Kitten KITTENS[] = {{2, 67, 156}, {3, 67, 136}, {4, 67, 116}};  // Baby, Child, Teen and up

static const Scene& feed() {
  const Scene* s = actionScene(Action::Feed);
  TEST_ASSERT_NOT_NULL(s);
  return *s;
}

static const PropAt* find(const Pose& pose, Prop prop) {
  for (int i = 0; i < pose.nProps; i++) {
    if (pose.props[i].prop == prop) return &pose.props[i];
  }
  return nullptr;
}

static void assertSamePose(const Pose& want, const Pose& got) {
  TEST_ASSERT_EQUAL(static_cast<int>(want.face), static_cast<int>(got.face));
  TEST_ASSERT_EQUAL(want.dy, got.dy);
  TEST_ASSERT_EQUAL(want.nProps, got.nProps);
  for (int i = 0; i < want.nProps; i++) {
    TEST_ASSERT_EQUAL(static_cast<int>(want.props[i].prop), static_cast<int>(got.props[i].prop));
    TEST_ASSERT_EQUAL(want.props[i].x, got.props[i].x);
    TEST_ASSERT_EQUAL(want.props[i].y, got.props[i].y);
  }
}

static void test_the_fish_is_at_the_mouth_at_550_ms_for_every_form() {
  for (const Kitten& kitten : KITTENS) {
    const Anchors at = kittenAnchors(kitten.scale);
    TEST_ASSERT_EQUAL(kitten.mouthX, at.mouthX);
    TEST_ASSERT_EQUAL(kitten.mouthY, at.mouthY);
    const PropAt* fish = find(sceneAt(feed(), 550, at), Prop::Fish);
    TEST_ASSERT_NOT_NULL_MESSAGE(fish, "no fish at 550 ms");
    TEST_ASSERT_EQUAL(kitten.mouthX, fish->x);
    TEST_ASSERT_EQUAL(kitten.mouthY, fish->y);
  }
}

static void test_feed_lasts_1500_ms_and_holds_its_last_pose_after() {
  TEST_ASSERT_EQUAL(1500, feed().ms);
  const Anchors at = kittenAnchors(4);
  const Pose last = sceneAt(feed(), 1499, at);
  TEST_ASSERT_EQUAL(static_cast<int>(Face::Happy), static_cast<int>(last.face));
  TEST_ASSERT_NOT_NULL(find(last, Prop::Bones));
  TEST_ASSERT_NOT_NULL(find(last, Prop::Heart));
  for (uint32_t t : {1500u, 1501u, 2000u, 60000u, UINT32_MAX}) assertSamePose(last, sceneAt(feed(), t, at));
}

static void test_the_fish_falls_further_in_each_equal_step() {
  const Anchors at = kittenAnchors(4);
  int lastY = find(sceneAt(feed(), 0, at), Prop::Fish)->y;
  int lastStep = 0;
  for (uint32_t t = 110; t <= 550; t += 110) {
    const PropAt* fish = find(sceneAt(feed(), t, at), Prop::Fish);
    TEST_ASSERT_NOT_NULL(fish);
    const int step = fish->y - lastY;
    TEST_ASSERT_GREATER_THAN_MESSAGE(lastStep, step, "the fish didn't speed up");
    lastY = fish->y;
    lastStep = step;
  }
}

static void test_every_prop_is_fully_on_screen_whenever_it_shows_for_every_form() {
  for (const Kitten& kitten : KITTENS) {
    const Anchors at = kittenAnchors(kitten.scale);
    for (uint32_t t = 0; t < feed().ms; t++) {
      const Pose pose = sceneAt(feed(), t, at);
      for (int i = 0; i < pose.nProps; i++) {
        const PropAt& p = pose.props[i];
        const PropSprite& sprite = PROP_SPRITES[static_cast<uint8_t>(p.prop)];
        const int w = sprite.w * PROP_SCALE, h = sprite.h * PROP_SCALE;
        const int left = p.x - w / 2, top = p.y - h / 2;
        char where[64];
        snprintf(where, sizeof(where), "scale %u, %u ms, prop %d", kitten.scale, t, static_cast<int>(p.prop));
        TEST_ASSERT_TRUE_MESSAGE(left >= 0 && left + w <= SCREEN_W, where);
        TEST_ASSERT_TRUE_MESSAGE(top >= 0 && top + h <= SCREEN_H, where);
      }
    }
  }
}

static void test_no_scene_ever_shows_more_than_4_props() {
  const Anchors at = kittenAnchors(4);
  for (Action a : ACTIONS) {
    const Scene* s = actionScene(a);
    if (!s) continue;
    for (uint32_t t = 0; t < s->ms; t++) {
      int shown = 0;
      for (int i = 0; i < s->nTracks; i++) shown += s->tracks[i].fromMs <= t && t < s->tracks[i].toMs;
      TEST_ASSERT_LESS_OR_EQUAL(4, shown);
      TEST_ASSERT_EQUAL(shown, sceneAt(*s, t, at).nProps);
    }
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_fish_is_at_the_mouth_at_550_ms_for_every_form);
  RUN_TEST(test_feed_lasts_1500_ms_and_holds_its_last_pose_after);
  RUN_TEST(test_the_fish_falls_further_in_each_equal_step);
  RUN_TEST(test_every_prop_is_fully_on_screen_whenever_it_shows_for_every_form);
  RUN_TEST(test_no_scene_ever_shows_more_than_4_props);
  return UNITY_END();
}
