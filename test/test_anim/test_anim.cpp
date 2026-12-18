// Native unit tests for the action scenes (ARCHITECTURE.md section 13): pio test -e native
// The moment each scene's storyboard promises, and the rules every scene keeps on the 135 x 240 screen.
#include <stdint.h>
#include <optional>
#include <unity.h>
#include "anim.h"
#include "sprites.h"

void setUp() {}
void tearDown() {}


// The kitten's open mouth on screen, for each size it is drawn at: centered across the
// 135-pixel screen, standing on y = 196, its mouth 16 sprite pixels across and 20 down.
struct Kitten { uint8_t scale; int16_t mouthX, mouthY; };
constexpr Kitten KITTENS[] = {{2, 67, 156}, {3, 67, 136}, {4, 67, 116}};  // Baby, Child, Teen and up

static const Scene& feed() { return actionScene(Action::Feed); }

// Every scene: one per Action, then Refused
static const Scene* const SCENES[] = {
  &actionScene(Action::Feed), &actionScene(Action::Snack), &actionScene(Action::Play),
  &actionScene(Action::Clean), &actionScene(Action::Sleep), &actionScene(Action::Wake),
  &actionScene(Action::Medicine), &REFUSED};

static std::optional<PropAt> find(const Pose& pose, Prop prop) {
  for (int i = 0; i < pose.nProps; i++) {
    if (pose.props[i].prop == prop) return pose.props[i];
  }
  return std::nullopt;
}

static void assertSamePose(const Pose& want, const Pose& got) {
  TEST_ASSERT_EQUAL(static_cast<int>(want.face), static_cast<int>(got.face));
  TEST_ASSERT_EQUAL(want.dx, got.dx);
  TEST_ASSERT_EQUAL(want.dy, got.dy);
  TEST_ASSERT_EQUAL(want.dim, got.dim);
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
    const std::optional<PropAt> fish = find(sceneAt(feed(), 550, at), Prop::Fish);
    TEST_ASSERT_TRUE_MESSAGE(fish, "no fish at 550 ms");
    TEST_ASSERT_EQUAL(kitten.mouthX, fish->x);
    TEST_ASSERT_EQUAL(kitten.mouthY, fish->y);
  }
}

static void test_feed_lasts_1500_ms_and_holds_its_last_pose_after() {
  TEST_ASSERT_EQUAL(1500, feed().ms);
  const Anchors at = kittenAnchors(4);
  const Pose last = sceneAt(feed(), 1499, at);
  TEST_ASSERT_EQUAL(static_cast<int>(Face::Happy), static_cast<int>(last.face));
  TEST_ASSERT_TRUE(find(last, Prop::Bones));
  TEST_ASSERT_TRUE(find(last, Prop::Heart));
  for (uint32_t t : {1500u, 1501u, 2000u, 60000u, UINT32_MAX}) assertSamePose(last, sceneAt(feed(), t, at));
}

static void test_every_scene_lasts_its_section_13_length_and_holds_its_last_pose() {
  const uint16_t ms[] = {1500, 1000, 1500, 1500, 1200, 1200, 1200, 600};  // in SCENES order
  const Anchors at = kittenAnchors(3);
  for (int i = 0; i < 8; i++) {
    TEST_ASSERT_EQUAL_MESSAGE(ms[i], SCENES[i]->ms, SCENES[i]->name);
    const Pose last = sceneAt(*SCENES[i], SCENES[i]->ms - 1, at);
    for (uint32_t t : {uint32_t(SCENES[i]->ms), 60000u, UINT32_MAX}) assertSamePose(last, sceneAt(*SCENES[i], t, at));
  }
}

static void test_the_cookie_is_at_the_mouth_at_400_ms() {
  for (const Kitten& kitten : KITTENS) {
    const Anchors at = kittenAnchors(kitten.scale);
    const std::optional<PropAt> cookie = find(sceneAt(actionScene(Action::Snack), 400, at), Prop::Cookie);
    TEST_ASSERT_TRUE(cookie);
    TEST_ASSERT_EQUAL(at.mouthX, cookie->x);
    TEST_ASSERT_EQUAL(at.mouthY, cookie->y);
  }
}

static void test_the_ball_is_caught_above_the_head_at_600_ms_and_the_kitten_jumped_for_it() {
  const Scene& play = actionScene(Action::Play);
  for (const Kitten& kitten : KITTENS) {
    const Anchors at = kittenAnchors(kitten.scale);
    const Pose pose = sceneAt(play, 600, at);
    const std::optional<PropAt> ball = find(pose, Prop::Ball);
    TEST_ASSERT_TRUE(ball);
    TEST_ASSERT_EQUAL(at.mouthX, ball->x);
    TEST_ASSERT_LESS_THAN(at.headY, ball->y);
    TEST_ASSERT_LESS_THAN(0, pose.dy);
    // It came in from the lower right, and leaves at the left edge
    const std::optional<PropAt> thrown = find(sceneAt(play, 0, at), Prop::Ball);
    TEST_ASSERT_GREATER_THAN(at.mouthX + 40, thrown->x);
    TEST_ASSERT_GREATER_THAN(at.headY, thrown->y);
    TEST_ASSERT_LESS_OR_EQUAL(10, find(sceneAt(play, 950, at), Prop::Ball)->x);
  }
}

static void test_the_sponge_crosses_the_kitten_by_1000_ms_with_its_eyes_shut() {
  const Scene& clean = actionScene(Action::Clean);
  const Anchors at = kittenAnchors(4);
  const std::optional<PropAt> start = find(sceneAt(clean, 250, at), Prop::Sponge);
  const std::optional<PropAt> end = find(sceneAt(clean, 1000, at), Prop::Sponge);
  TEST_ASSERT_TRUE(start);
  TEST_ASSERT_TRUE(end);
  TEST_ASSERT_LESS_THAN(at.mouthX - 40, start->x);
  TEST_ASSERT_GREATER_THAN(at.mouthX + 40, end->x);
  TEST_ASSERT_EQUAL_MESSAGE(end->x, find(sceneAt(clean, 1149, at), Prop::Sponge)->x, "still wiping after 1000 ms");
  for (uint32_t t = 0; t < 1150; t += 50) {
    TEST_ASSERT_EQUAL(static_cast<int>(Face::Shut), static_cast<int>(sceneAt(clean, t, at).face));
  }
}

// dim at t, from bright (0) to dark (DIM_MAX)
static int dimAt(const Scene& s, uint32_t t) { return sceneAt(s, t, kittenAnchors(4)).dim; }

static void test_sleep_darkens_in_three_steps_to_dim_3_by_900_ms_and_ends_as_a_sleeping_pet() {
  const Scene& sleep = actionScene(Action::Sleep);
  TEST_ASSERT_EQUAL(0, dimAt(sleep, 0));
  int steps = 0;
  for (uint32_t t = 1; t < sleep.ms; t++) {
    const int step = dimAt(sleep, t) - dimAt(sleep, t - 1);
    TEST_ASSERT_TRUE(step == 0 || step == 1);
    steps += step;
  }
  TEST_ASSERT_EQUAL(3, steps);
  TEST_ASSERT_EQUAL(DIM_MAX, dimAt(sleep, 900));
  TEST_ASSERT_EQUAL(static_cast<int>(Face::Shut), static_cast<int>(sceneAt(sleep, 1199, kittenAnchors(4)).face));
  TEST_ASSERT_TRUE(find(sceneAt(sleep, 700, kittenAnchors(4)), Prop::Moon));
}

static void test_wake_brightens_from_dim_3_to_0_and_squashes_before_it_springs() {
  const Scene& wake = actionScene(Action::Wake);
  const Anchors at = kittenAnchors(4);
  TEST_ASSERT_EQUAL(DIM_MAX, dimAt(wake, 0));
  for (uint32_t t = 1; t < wake.ms; t++) TEST_ASSERT_LESS_OR_EQUAL(dimAt(wake, t - 1), dimAt(wake, t));
  TEST_ASSERT_EQUAL(0, dimAt(wake, 900));
  uint32_t squash = 0, spring = 0;
  for (uint32_t t = 0; t < wake.ms; t++) {
    const int dy = sceneAt(wake, t, at).dy;
    if (dy > 4 && !squash) squash = t;
    if (dy < 0 && !spring) spring = t;
  }
  TEST_ASSERT_TRUE(squash > 0 && spring > squash);
  TEST_ASSERT_TRUE(find(sceneAt(wake, 900, at), Prop::Sun)->y < find(sceneAt(wake, 0, at), Prop::Sun)->y);
}

static void test_the_pill_is_at_the_mouth_at_400_ms_then_a_sour_face_then_happy() {
  const Scene& medicine = actionScene(Action::Medicine);
  for (const Kitten& kitten : KITTENS) {
    const Anchors at = kittenAnchors(kitten.scale);
    const std::optional<PropAt> pill = find(sceneAt(medicine, 400, at), Prop::Pill);
    TEST_ASSERT_TRUE(pill);
    TEST_ASSERT_EQUAL(at.mouthX, pill->x);
    TEST_ASSERT_EQUAL(at.mouthY, pill->y);
  }
  TEST_ASSERT_EQUAL(static_cast<int>(Face::Sour), static_cast<int>(sceneAt(medicine, 600, kittenAnchors(4)).face));
  const Pose end = sceneAt(medicine, 1000, kittenAnchors(4));
  TEST_ASSERT_EQUAL(static_cast<int>(Face::Happy), static_cast<int>(end.face));
  TEST_ASSERT_TRUE(find(end, Prop::Plus));
}

static void test_refused_shows_a_cross_over_the_head_and_shakes_it() {
  const Anchors at = kittenAnchors(4);
  int turns = 0, lastDx = 0;
  for (uint32_t t = 0; t < REFUSED.ms; t++) {
    const Pose pose = sceneAt(REFUSED, t, at);
    const std::optional<PropAt> cross = find(pose, Prop::Cross);
    TEST_ASSERT_TRUE(cross);
    TEST_ASSERT_LESS_THAN(at.headY, cross->y);
    if (pose.dx && lastDx && (pose.dx > 0) != (lastDx > 0)) turns++;
    if (pose.dx) lastDx = pose.dx;
  }
  TEST_ASSERT_GREATER_OR_EQUAL(4, turns);
  TEST_ASSERT_EQUAL(0, sceneAt(REFUSED, REFUSED.ms - 1, at).dx);
}

// Only Sleep and Wake change the light. Every other scene keeps the pet's own, so a sleeping
// pet that refuses stays in the dark.
static void test_only_sleep_and_wake_dim_the_screen() {
  for (const Scene* s : SCENES) {
    if (s == &actionScene(Action::Sleep) || s == &actionScene(Action::Wake)) continue;
    for (uint32_t t = 0; t < s->ms; t++) TEST_ASSERT_EQUAL_MESSAGE(DIM_REST, dimAt(*s, t), s->name);
  }
}

static void test_the_fish_falls_further_in_each_equal_step() {
  const Anchors at = kittenAnchors(4);
  int lastY = find(sceneAt(feed(), 0, at), Prop::Fish)->y;
  int lastStep = 0;
  for (uint32_t t = 110; t <= 550; t += 110) {
    const std::optional<PropAt> fish = find(sceneAt(feed(), t, at), Prop::Fish);
    TEST_ASSERT_TRUE(fish);
    const int step = fish->y - lastY;
    TEST_ASSERT_GREATER_THAN_MESSAGE(lastStep, step, "the fish didn't speed up");
    lastY = fish->y;
    lastStep = step;
  }
}

static void test_every_prop_is_on_screen_and_above_the_bar_and_poops_for_every_form() {
  for (const Scene* s : SCENES) {
  for (const Kitten& kitten : KITTENS) {
    const Anchors at = kittenAnchors(kitten.scale);
    for (uint32_t t = 0; t < s->ms; t++) {
      const Pose pose = sceneAt(*s, t, at);
      for (int i = 0; i < pose.nProps; i++) {
        const PropAt& p = pose.props[i];
        const PropSprite& sprite = PROP_SPRITES[static_cast<uint8_t>(p.prop)];
        const int w = sprite.w * PROP_SCALE, h = sprite.h * PROP_SCALE;
        const int left = p.x - w / 2, top = p.y - h / 2;
        char where[64];
        snprintf(where, sizeof(where), "%s, scale %u, %u ms, prop %d", s->name, kitten.scale, t,
                 static_cast<int>(p.prop));
        TEST_ASSERT_TRUE_MESSAGE(left >= 0 && left + w <= SCREEN_W, where);
        TEST_ASSERT_TRUE_MESSAGE(top >= 0 && top + h <= PROP_FLOOR, where);  // clear of the bar and poops
      }
    }
  }
  }
}

static void test_no_scene_ever_shows_more_than_4_props() {
  const Anchors at = kittenAnchors(4);
  for (const Scene* s : SCENES) {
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
  RUN_TEST(test_every_scene_lasts_its_section_13_length_and_holds_its_last_pose);
  RUN_TEST(test_the_cookie_is_at_the_mouth_at_400_ms);
  RUN_TEST(test_the_ball_is_caught_above_the_head_at_600_ms_and_the_kitten_jumped_for_it);
  RUN_TEST(test_the_sponge_crosses_the_kitten_by_1000_ms_with_its_eyes_shut);
  RUN_TEST(test_sleep_darkens_in_three_steps_to_dim_3_by_900_ms_and_ends_as_a_sleeping_pet);
  RUN_TEST(test_wake_brightens_from_dim_3_to_0_and_squashes_before_it_springs);
  RUN_TEST(test_the_pill_is_at_the_mouth_at_400_ms_then_a_sour_face_then_happy);
  RUN_TEST(test_refused_shows_a_cross_over_the_head_and_shakes_it);
  RUN_TEST(test_only_sleep_and_wake_dim_the_screen);
  RUN_TEST(test_every_prop_is_on_screen_and_above_the_bar_and_poops_for_every_form);
  RUN_TEST(test_no_scene_ever_shows_more_than_4_props);
  return UNITY_END();
}
