// Native unit tests for the web app's rules (ARCHITECTURE.md section 12): pio test -e native
// The action parser and the POST answers, the action queue, and the GET /api/pet JSON.
#include <string.h>
#include <string>
#include <unity.h>
#include "web_api.h"

void setUp() {}
void tearDown() {}

constexpr uint32_t START_EPOCH = 1000000;

// The Baby a new egg hatches into, 5 minutes later
static PetState hatched() {
  PetState s = petNew(START_EPOCH);
  petTick(s, 5);
  return s;
}

static std::optional<Action> parse(const std::string& body) { return parseAction(body.data(), body.size()); }

static std::string json(const PetState& s) {
  char out[PET_JSON_MAX];
  const size_t n = petJson(s, out, sizeof(out));
  TEST_ASSERT_TRUE_MESSAGE(n > 0, "petJson didn't fit in PET_JSON_MAX");
  return std::string(out, n);
}

// The "can" list of a pet's JSON, such as ["wake"]
static std::string can(const PetState& s) {
  const std::string all = json(s);
  const size_t start = all.find("\"can\":");
  TEST_ASSERT_TRUE(start != std::string::npos);
  return all.substr(start + 6, all.size() - start - 7);  // to just before the closing }
}

static void test_each_action_key_parses_to_its_action() {
  const struct { const char* key; Action action; } KEYS[] = {
    {"feed", Action::Feed}, {"snack", Action::Snack}, {"play", Action::Play},
    {"clean", Action::Clean}, {"sleep", Action::Sleep}, {"wake", Action::Wake},
    {"medicine", Action::Medicine}};
  for (const auto& k : KEYS) {
    const std::optional<Action> got = parse(std::string("{\"action\":\"") + k.key + "\"}");
    TEST_ASSERT_TRUE_MESSAGE(got.has_value(), k.key);
    TEST_ASSERT_EQUAL_MESSAGE(static_cast<int>(k.action), static_cast<int>(*got), k.key);
    TEST_ASSERT_EQUAL_STRING(k.key, actionKey(k.action));
  }
}

static void test_spaces_and_newlines_between_tokens_are_allowed() {
  const std::optional<Action> got = parse(" {\n  \"action\" : \"play\"\r\n}\n");
  TEST_ASSERT_TRUE(got.has_value());
  TEST_ASSERT_EQUAL(static_cast<int>(Action::Play), static_cast<int>(*got));
}

static void test_anything_but_one_known_action_is_refused() {
  const std::string BAD[] = {
    "", " ", "{}", "feed", "\"feed\"", "[\"feed\"]", "null",
    "{\"action\":\"dance\"}",            // not an action
    "{\"action\":\"FEED\"}",             // keys are lowercase
    "{\"action\":\"Feed\"}",
    "{\"action\":\"feeds\"}",            // a key with more after it
    "{\"action\":\"fee\"}",              // part of a key
    "{\"action\":\"\"}",
    "{\"action\":\" feed\"}",            // spaces inside the string are part of it
    "{\"action\":feed}",                 // not a string
    "{\"action\":\"feed\"",              // never closed
    "{\"action\":\"feed",
    "{\"action\":\"feed\"}}",
    "{\"action\":\"feed\"}x",            // anything after the object
    "{\"action\":\"feed\",\"action\":\"play\"}",
    "{\"action\":\"feed\",\"extra\":1}",
    "{\"act\":\"feed\"}",
    "{\"Action\":\"feed\"}",
    "{action:\"feed\"}",
    "{'action':'feed'}",
    "{\"action\":\"fe\\u0065d\"}",       // escapes are not decoded
    std::string("{\"action\":\"fe\0ed\"}", 18),  // a NUL inside
    std::string("{\"action\":\"feed\"}\0", 18),  // a NUL after
    "action=feed",                       // a form, not JSON
  };
  for (const std::string& body : BAD) {
    TEST_ASSERT_FALSE_MESSAGE(parse(body).has_value(), body.c_str());
  }
}

static void test_a_good_post_is_queued_with_202() {
  ActionQueue q;
  const std::string body = "{\"action\":\"clean\"}";
  const Posted p = postAction(q, body.data(), body.size());
  TEST_ASSERT_EQUAL(202, p.status);
  TEST_ASSERT_EQUAL(static_cast<int>(Action::Clean), static_cast<int>(*p.action));
  const std::optional<Action> queued = q.pop();
  TEST_ASSERT_TRUE(queued.has_value());
  TEST_ASSERT_EQUAL(static_cast<int>(Action::Clean), static_cast<int>(*queued));
  TEST_ASSERT_FALSE(q.pop().has_value());
}

static void test_a_bad_post_gets_400_and_queues_nothing() {
  ActionQueue q;
  const std::string body = "{\"action\":\"dance\"}";
  const Posted p = postAction(q, body.data(), body.size());
  TEST_ASSERT_EQUAL(400, p.status);
  TEST_ASSERT_FALSE(p.action.has_value());
  TEST_ASSERT_FALSE(q.pop().has_value());
}

static void test_a_body_over_64_bytes_gets_413_even_if_it_starts_well() {
  ActionQueue q;
  const std::string body = "{\"action\":\"feed\"}";  // the first bytes of a longer body
  Posted p = postAction(q, body.data(), ACTION_BODY_MAX + 1);
  TEST_ASSERT_EQUAL(413, p.status);
  TEST_ASSERT_FALSE(q.pop().has_value());
  const std::string padded = "{\"action\":\"feed\"" + std::string(ACTION_BODY_MAX - 17, ' ') + "}";
  TEST_ASSERT_EQUAL(ACTION_BODY_MAX, padded.size());
  p = postAction(q, padded.data(), padded.size());  // exactly 64 bytes is still allowed
  TEST_ASSERT_EQUAL(202, p.status);
}

static void test_a_full_queue_answers_503_and_keeps_what_it_has() {
  ActionQueue q;
  const std::string bodies[] = {"{\"action\":\"feed\"}", "{\"action\":\"play\"}",
                                "{\"action\":\"clean\"}", "{\"action\":\"sleep\"}"};
  for (const std::string& b : bodies) TEST_ASSERT_EQUAL(202, postAction(q, b.data(), b.size()).status);
  const std::string more = "{\"action\":\"snack\"}";
  TEST_ASSERT_EQUAL(503, postAction(q, more.data(), more.size()).status);
  const Action want[] = {Action::Feed, Action::Play, Action::Clean, Action::Sleep};
  for (Action a : want) TEST_ASSERT_EQUAL(static_cast<int>(a), static_cast<int>(*q.pop()));
  TEST_ASSERT_FALSE(q.pop().has_value());
}

static void test_the_queue_is_first_in_first_out_across_its_wrap() {
  ActionQueue q;
  for (int round = 0; round < 10; round++) {  // head goes round the 4 slots several times
    TEST_ASSERT_TRUE(q.push(Action::Feed));
    TEST_ASSERT_TRUE(q.push(Action::Wake));
    TEST_ASSERT_TRUE(q.push(Action::Medicine));
    TEST_ASSERT_EQUAL(static_cast<int>(Action::Feed), static_cast<int>(*q.pop()));
    TEST_ASSERT_EQUAL(static_cast<int>(Action::Wake), static_cast<int>(*q.pop()));
    TEST_ASSERT_EQUAL(static_cast<int>(Action::Medicine), static_cast<int>(*q.pop()));
    TEST_ASSERT_FALSE(q.pop().has_value());
  }
}

static void test_pet_json_carries_the_state_line_fields() {
  TEST_ASSERT_EQUAL_STRING(
    "{\"stage\":\"Baby\",\"form\":\"Baby\",\"full\":80,\"happy\":80,\"hyg\":100,\"energy\":100,"
    "\"poops\":0,\"asleep\":false,\"sick\":false,\"age\":5,\"mistakes\":0,\"last\":1000300,"
    "\"can\":[\"feed\",\"snack\",\"play\",\"clean\",\"sleep\"]}",
    json(hatched()).c_str());
}

static void test_can_lists_only_the_actions_the_pet_takes_now() {
  TEST_ASSERT_EQUAL_STRING("[]", can(petNew(START_EPOCH)).c_str());  // an Egg takes nothing

  PetState asleep = hatched();
  petApply(asleep, Action::Sleep);
  TEST_ASSERT_EQUAL_STRING("[\"wake\"]", can(asleep).c_str());

  PetState sick = hatched();
  sick.sick = true;  // a sick pet won't play, and takes Medicine
  TEST_ASSERT_EQUAL_STRING("[\"feed\",\"snack\",\"clean\",\"sleep\",\"medicine\"]", can(sick).c_str());

  PetState gone = hatched();
  gone.stage = Stage::Gone;
  gone.form = Form::Gone;
  TEST_ASSERT_EQUAL_STRING("[]", can(gone).c_str());
  TEST_ASSERT_TRUE(json(gone).find("\"stage\":\"Gone\",\"form\":\"Gone\"") != std::string::npos);
}

static void test_the_longest_pet_fits_and_a_short_buffer_is_never_overrun() {
  PetState big = hatched();
  big.stage = Stage::Adult;
  big.form = Form::Scruffy;
  big.careMistakes = UINT16_MAX;
  big.ageMinutes = UINT32_MAX;
  big.lastTickEpoch = UINT32_MAX;
  big.poops = MAX_POOPS;
  const std::string all = json(big);
  TEST_ASSERT_TRUE(all.find("\"age\":4294967295,\"mistakes\":65535,\"last\":4294967295") != std::string::npos);

  char out[40];
  memset(out, '#', sizeof(out));
  TEST_ASSERT_EQUAL(0, petJson(big, out, 32));  // too small: 0, and nothing past byte 32
  for (size_t i = 32; i < sizeof(out); i++) TEST_ASSERT_EQUAL('#', out[i]);
  std::string exact(all.size(), '#');  // room for every character, but not the NUL after them
  TEST_ASSERT_EQUAL(0, petJson(big, exact.data(), exact.size()));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_each_action_key_parses_to_its_action);
  RUN_TEST(test_spaces_and_newlines_between_tokens_are_allowed);
  RUN_TEST(test_anything_but_one_known_action_is_refused);
  RUN_TEST(test_a_good_post_is_queued_with_202);
  RUN_TEST(test_a_bad_post_gets_400_and_queues_nothing);
  RUN_TEST(test_a_body_over_64_bytes_gets_413_even_if_it_starts_well);
  RUN_TEST(test_a_full_queue_answers_503_and_keeps_what_it_has);
  RUN_TEST(test_the_queue_is_first_in_first_out_across_its_wrap);
  RUN_TEST(test_pet_json_carries_the_state_line_fields);
  RUN_TEST(test_can_lists_only_the_actions_the_pet_takes_now);
  RUN_TEST(test_the_longest_pet_fits_and_a_short_buffer_is_never_overrun);
  return UNITY_END();
}
