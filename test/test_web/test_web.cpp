#include <stdio.h>
#include <string.h>
#include <memory>
#include <string>
#include <unity.h>
#include "net.h"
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

static SetupPosted setupOf(const std::string& body) { return postSetup(body.data(), body.size()); }

static const char* const SETUP_KEYS[] = {"ssid", "pass", "host", "user", "key", "tz"};
static const std::string GOOD_VALUES[] = {"Home", "hunter2hunter2", "abc.s1.eu.hivemq.cloud", "stick",
                                          "s3cret", "PST8PDT%2CM3.2.0%2CM11.1.0"};

static std::string goodFormBut(const char* key, const char* value, bool dropKey) {
  std::string body;
  for (int i = 0; i < 6; i++) {
    const bool changed = strcmp(SETUP_KEYS[i], key) == 0;
    if (changed && dropKey) continue;
    body += (body.empty() ? "" : "&") + std::string(SETUP_KEYS[i]) + "=" + (changed ? value : GOOD_VALUES[i]);
  }
  return body;
}
static std::string form() { return goodFormBut("", "", false); }
static std::string formWith(const char* key, const char* value) { return goodFormBut(key, value, false); }
static std::string formWithout(const char* key) { return goodFormBut(key, "", true); }

static void assertRefused(const std::string& body, int status, const char* field, const char* error) {
  const SetupPosted p = setupOf(body);
  TEST_ASSERT_EQUAL_MESSAGE(status, p.status, body.c_str());
  TEST_ASSERT_EQUAL_STRING_MESSAGE(field, p.field, body.c_str());
  TEST_ASSERT_EQUAL_STRING_MESSAGE(error, p.error, body.c_str());
  TEST_ASSERT_EQUAL_STRING_MESSAGE("", p.setup.pass, "a refused form must hand back no password");
}

static void test_a_good_setup_is_decoded_field_by_field() {
  const SetupPosted p = setupOf(
    "tz=PST8PDT%2CM3.2.0%2CM11.1.0&key=k%2Bey&user=stick&host=abc.s1.eu.hivemq.cloud"
    "&pass=p%40ss+word%26%3D1&ssid=My+Home%20Wi-Fi");
  TEST_ASSERT_EQUAL(200, p.status);
  TEST_ASSERT_NULL(p.error);
  TEST_ASSERT_EQUAL_STRING("My Home Wi-Fi", p.setup.ssid);
  TEST_ASSERT_EQUAL_STRING("p@ss word&=1", p.setup.pass);
  TEST_ASSERT_EQUAL_STRING("abc.s1.eu.hivemq.cloud", p.setup.brokerHost);
  TEST_ASSERT_EQUAL_STRING("stick", p.setup.brokerUser);
  TEST_ASSERT_EQUAL_STRING("k+ey", p.setup.brokerPass);
  TEST_ASSERT_EQUAL_STRING("PST8PDT,M3.2.0,M11.1.0", p.setup.tz);
}

static void test_each_missing_field_is_refused_by_name() {
  TEST_ASSERT_EQUAL(200, setupOf(form()).status);
  for (const char* key : SETUP_KEYS) assertRefused(formWithout(key), 400, key, "missing");
  assertRefused("", 400, "ssid", "missing");
}

// Every byte of every field at its longest, each sent as %XX: the longest form a browser can send.
static std::string encoded(const std::string& value) {
  std::string out;
  for (unsigned char c : value) {
    char hex[4];
    snprintf(hex, sizeof(hex), "%%%02X", c);
    out += hex;
  }
  return out;
}

static void test_every_field_at_its_longest_fits_and_one_byte_more_gets_413() {
  const std::string tz = std::string(TZ_MAX - 1, 'A') + "8";
  const std::string body = "ssid=" + encoded(std::string(SSID_MAX, 's')) +
                           "&pass=" + encoded(std::string(WIFI_PASS_MAX, 'p')) +
                           "&host=" + encoded(std::string(BROKER_HOST_MAX, 'h')) +
                           "&user=" + encoded(std::string(BROKER_USER_MAX, 'u')) +
                           "&key=" + encoded(std::string(BROKER_PASS_MAX, 'k')) + "&tz=" + encoded(tz);
  TEST_ASSERT_EQUAL(SETUP_BODY_MAX, body.size());
  const SetupPosted p = setupOf(body);
  TEST_ASSERT_EQUAL(200, p.status);
  TEST_ASSERT_EQUAL(SSID_MAX, strlen(p.setup.ssid));
  TEST_ASSERT_EQUAL(WIFI_PASS_MAX, strlen(p.setup.pass));
  TEST_ASSERT_EQUAL(BROKER_HOST_MAX, strlen(p.setup.brokerHost));
  TEST_ASSERT_EQUAL(BROKER_USER_MAX, strlen(p.setup.brokerUser));
  TEST_ASSERT_EQUAL(BROKER_PASS_MAX, strlen(p.setup.brokerPass));
  TEST_ASSERT_EQUAL_STRING(tz.c_str(), p.setup.tz);
  const std::string longer = body + "8";
  const SetupPosted over = postSetup(longer.data(), longer.size());
  TEST_ASSERT_EQUAL(413, over.status);
  TEST_ASSERT_EQUAL_STRING("too long", over.error);
}

static void test_a_wifi_name_over_32_bytes_is_refused() {
  TEST_ASSERT_EQUAL(200, setupOf(formWith("ssid", std::string(32, 'A').c_str())).status);
  assertRefused(formWith("ssid", std::string(33, 'A').c_str()), 400, "ssid", "too long");
  std::string accents;
  for (int i = 0; i < 16; i++) accents += "%C3%A9";
  const SetupPosted p = setupOf(formWith("ssid", accents.c_str()));
  TEST_ASSERT_EQUAL(200, p.status);
  TEST_ASSERT_EQUAL(32, strlen(p.setup.ssid));
  assertRefused(formWith("ssid", (accents + "%C3%A9").c_str()), 400, "ssid", "too long");
}

static void test_each_field_keeps_to_its_length() {
  assertRefused(formWith("ssid", ""), 400, "ssid", "empty");
  assertRefused(formWith("tz", ""), 400, "tz", "empty");
  TEST_ASSERT_EQUAL(200, setupOf(formWith("pass", "")).status);
  assertRefused(formWith("pass", "seven77"), 400, "pass", "too short");
  TEST_ASSERT_EQUAL(200, setupOf(formWith("pass", std::string(63, 'p').c_str())).status);
  assertRefused(formWith("pass", std::string(64, 'p').c_str()), 400, "pass", "too long");
  for (const char* key : {"host", "user", "key"}) TEST_ASSERT_EQUAL(200, setupOf(formWith(key, "")).status);
  assertRefused(formWith("host", std::string(64, 'h').c_str()), 400, "host", "too long");
  assertRefused(formWith("user", std::string(33, 'u').c_str()), 400, "user", "too long");
  assertRefused(formWith("key", std::string(65, 'k').c_str()), 400, "key", "too long");
}

static void test_a_malformed_form_is_refused() {
  assertRefused(form() + "&extra=1", 400, "", "unknown");
  assertRefused(form() + "&ssid=Again", 400, "ssid", "twice");
  assertRefused(form() + "&tz", 400, "", "unknown");
  assertRefused("ssid=Home&&" + formWithout("ssid"), 400, "", "unknown");
  assertRefused(formWith("ssid", "Ho%G1me"), 400, "ssid", "bad encoding");
  assertRefused(formWith("pass", "hunter2hunter2%4"), 400, "pass", "bad encoding");
  assertRefused(formWith("pass", "hunter2hunter2%"), 400, "pass", "bad encoding");
  assertRefused(formWith("ssid", "Ho%00me"), 400, "ssid", "bad encoding");
  assertRefused("SSID=Home&pass=&host=&user=&key=&tz=UTC0", 400, "", "unknown");
  assertRefused("{\"ssid\":\"Home\"}", 400, "", "unknown");
}

static void test_the_time_zone_must_look_like_a_posix_one() {
  for (const char* tz : {"UTC0", "JST-9", "IST-5:30", "%3C%2B0530%3E-5:30",
                         "AEST-10AEDT%2CM10.1.0%2CM4.1.0/3", "GMT0BST%2CM3.5.0/1%2CM10.5.0"}) {
    TEST_ASSERT_EQUAL_MESSAGE(200, setupOf(formWith("tz", tz)).status, tz);
  }
  for (const char* tz : {"PST", "8PST", "America/Los_Angeles", "-8", "UTC0%3B"}) {
    assertRefused(formWith("tz", tz), 400, "tz", "not a time zone");
  }
}

static void test_an_m8_wifi_on_loads_as_local() {
  TEST_ASSERT_EQUAL(static_cast<int>(WifiMode::Local), static_cast<int>(savedWifiMode(std::nullopt, true)));
  TEST_ASSERT_EQUAL(static_cast<int>(WifiMode::Off), static_cast<int>(savedWifiMode(std::nullopt, false)));
  TEST_ASSERT_EQUAL(static_cast<int>(WifiMode::Off), static_cast<int>(savedWifiMode(std::nullopt, std::nullopt)));
  TEST_ASSERT_EQUAL(static_cast<int>(WifiMode::Online), static_cast<int>(savedWifiMode(2, true)));
  TEST_ASSERT_EQUAL(static_cast<int>(WifiMode::Off), static_cast<int>(savedWifiMode(7, std::nullopt)));
}

struct FakeRadio {
  bool running[NUM_WIFI_MODES] = {};

  bool& on(WifiMode m) { return running[static_cast<int>(m)]; }
  bool on(WifiMode m) const { return running[static_cast<int>(m)]; }
  int changes = 0;

  int count() const { return on(WifiMode::Local) + on(WifiMode::Online); }
  WifiMode mode() const { return on(WifiMode::Local) ? WifiMode::Local : on(WifiMode::Online) ? WifiMode::Online : WifiMode::Off; }

  void set(WifiMode wanted) {
    const RadioPlan plan = wifiPlan(mode(), wanted);
    if (plan.stop) {
      for (bool& r : running) r = false;
      changes++;
    }
    if (plan.start != WifiMode::Off) {
      on(plan.start) = true;
      changes++;
    }
  }
};

static void test_each_mode_change_leaves_one_mode_running() {
  constexpr WifiMode MODES[] = {WifiMode::Off, WifiMode::Local, WifiMode::Online};
  for (WifiMode from : MODES) {
    for (WifiMode to : MODES) {
      FakeRadio radio;
      radio.set(from);
      radio.set(to);
      TEST_ASSERT_EQUAL(to == WifiMode::Off ? 0 : 1, radio.count());
      TEST_ASSERT_EQUAL(static_cast<int>(to), static_cast<int>(radio.mode()));
      const int changes = radio.changes;
      radio.set(to);
      TEST_ASSERT_EQUAL(changes, radio.changes);
    }
  }
}

static void test_the_settings_item_steps_off_local_online_and_back() {
  FakeRadio radio;
  const WifiMode want[] = {WifiMode::Local, WifiMode::Online, WifiMode::Off, WifiMode::Local};
  for (WifiMode w : want) {
    radio.set(nextWifiMode(radio.mode()));
    TEST_ASSERT_EQUAL(static_cast<int>(w), static_cast<int>(radio.mode()));
    TEST_ASSERT_TRUE(radio.count() <= 1);
  }
}

static void test_the_topics_are_named_after_the_id() {
  const Topics t = topicsFor("k7m2qz9x");
  TEST_ASSERT_EQUAL_STRING("tama/k7m2qz9x/state", t.state);
  TEST_ASSERT_EQUAL_STRING("tama/k7m2qz9x/action", t.action);
  TEST_ASSERT_EQUAL_STRING("tama/k7m2qz9x/online", t.online);
  TEST_ASSERT_EQUAL_STRING("tama/k7m2qz9x/msg", t.msg);
}

static std::string stateOf(const PetState& s, uint32_t at, Firmware fw = {10200, 0, 0}, Inbox inbox = {}) {
  char out[STATE_JSON_MAX];
  const size_t n = stateJson(s, fw, at, inbox, out, sizeof(out));
  TEST_ASSERT_TRUE_MESSAGE(n > 0, "stateJson didn't fit in STATE_JSON_MAX");
  return std::string(out, n);
}

static void test_the_state_json_is_the_pet_json_plus_the_firmware_at_and_the_inbox() {
  const PetState s = hatched();
  const std::string pet = json(s);
  const std::string head = pet.substr(0, pet.size() - 1);
  const std::string none = ",\"notes\":0,\"read\":0,\"voice\":0,\"heard\":0}";
  TEST_ASSERT_EQUAL_STRING((head + ",\"fw\":10200,\"at\":1765000123" + none).c_str(), stateOf(s, 1765000123).c_str());
  TEST_ASSERT_EQUAL_STRING((head + ",\"fw\":10200,\"fwnew\":10300,\"at\":7" + none).c_str(),
                           stateOf(s, 7, {10200, 10300, 0}).c_str());
  TEST_ASSERT_EQUAL_STRING((head + ",\"fw\":10200,\"fwfail\":10300,\"at\":7" + none).c_str(),
                           stateOf(s, 7, {10200, 0, 10300}).c_str());
  TEST_ASSERT_EQUAL_STRING(
      (head + ",\"fw\":10200,\"at\":7,\"notes\":2,\"read\":3735928559,\"voice\":0,\"heard\":0}").c_str(),
      stateOf(s, 7, {10200, 0, 0}, {2, 0xDEADBEEF, 0, 0}).c_str());
  // A voice kept and not heard, then heard: the page shows Delivered, then Heard.
  TEST_ASSERT_EQUAL_STRING(
      (head + ",\"fw\":10200,\"at\":7,\"notes\":0,\"read\":0,\"voice\":2882400001,\"heard\":0}").c_str(),
      stateOf(s, 7, {10200, 0, 0}, {0, 0, 0xABCDEF01, 0}).c_str());
  TEST_ASSERT_EQUAL_STRING(
      (head + ",\"fw\":10200,\"at\":7,\"notes\":0,\"read\":0,\"voice\":2882400001,\"heard\":2882400001}").c_str(),
      stateOf(s, 7, {10200, 0, 0}, {0, 0, 0xABCDEF01, 0xABCDEF01}).c_str());
}

static void test_the_longest_state_fits_and_a_short_buffer_is_never_overrun() {
  PetState big = hatched();
  big.stage = Stage::Adult;
  big.form = Form::Scruffy;
  big.careMistakes = UINT16_MAX;
  big.ageMinutes = UINT32_MAX;
  big.lastTickEpoch = UINT32_MAX;
  big.poops = MAX_POOPS;
  const Firmware fw{UINT32_MAX, UINT32_MAX, UINT32_MAX};
  const Inbox inbox{UINT8_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX};
  const std::string tail =
      ",\"at\":4294967295,\"notes\":255,\"read\":4294967295,\"voice\":4294967295,\"heard\":4294967295}";
  const std::string all = stateOf(big, UINT32_MAX, fw, inbox);
  TEST_ASSERT_TRUE(all.size() < STATE_JSON_MAX);
  TEST_ASSERT_TRUE(all.find(tail) == all.size() - tail.size());

  // Every length short of the whole: nothing written past cap, and 0 returned
  for (size_t cap = 0; cap <= all.size(); cap++) {
    std::string out(cap + 8, '#');
    TEST_ASSERT_EQUAL(0, stateJson(big, fw, UINT32_MAX, inbox, out.data(), cap));
    for (size_t i = cap; i < out.size(); i++) TEST_ASSERT_EQUAL('#', out[i]);
  }
}

static Posted message(ActionQueue& q, const char* topic, const std::string& payload) {
  const Topics t = topicsFor("k7m2qz9x");
  return mqttAction(q, t, topic, reinterpret_cast<const uint8_t*>(payload.data()), payload.size());
}

static void test_an_action_message_goes_through_the_post_parser() {
  ActionQueue q;
  const Posted p = message(q, "tama/k7m2qz9x/action", "{\"action\":\"feed\"}");
  TEST_ASSERT_EQUAL(202, p.status);
  TEST_ASSERT_TRUE(q.pop() == Action::Feed);
  TEST_ASSERT_EQUAL(400, message(q, "tama/k7m2qz9x/action", "{\"action\":\"dance\"}").status);
  TEST_ASSERT_EQUAL(400, message(q, "tama/k7m2qz9x/action", "").status);
  TEST_ASSERT_EQUAL(413, message(q, "tama/k7m2qz9x/action", "{\"action\":\"feed\"" + std::string(48, ' ') + "}").status);
  TEST_ASSERT_TRUE(q.empty());
}

static std::optional<UpdateCommand> command(const std::string& body) {
  // A heap copy of exactly body's bytes, so AddressSanitizer catches a read past its end
  std::unique_ptr<char[]> copy(new char[body.size() ? body.size() : 1]);
  memcpy(copy.get(), body.data(), body.size());
  return parseUpdateCommand(copy.get(), body.size());
}

static void test_check_and_install_commands_parse() {
  std::optional<UpdateCommand> c = command("{\"cmd\":\"check\"}");
  TEST_ASSERT_TRUE(c && c->kind == UpdateCommand::Check && c->version == 0);
  c = command(" { \"cmd\" : \"install\" ,\n \"version\" : 10300 } \n");
  TEST_ASSERT_TRUE(c && c->kind == UpdateCommand::Install && c->version == 10300);
  c = command("{\"cmd\":\"install\",\"version\":999999}");
  TEST_ASSERT_TRUE(c && c->version == 999999);
  c = command("{\"cmd\":\"install\",\"version\":1}");
  TEST_ASSERT_TRUE(c && c->version == 1);
  TEST_ASSERT_TRUE(c && !c->retry);
}

static void test_an_install_may_ask_to_retry_with_exactly_true() {
  std::optional<UpdateCommand> c = command("{\"cmd\":\"install\",\"version\":10300,\"retry\":true}");
  TEST_ASSERT_TRUE(c && c->kind == UpdateCommand::Install && c->version == 10300 && c->retry);
  c = command(" { \"cmd\" : \"install\" , \"version\" : 10300 ,\n \"retry\" : true } \n");
  TEST_ASSERT_TRUE(c && c->version == 10300 && c->retry);
  const char* BAD[] = {
    "{\"cmd\":\"install\",\"version\":10300,\"retry\":false}",
    "{\"cmd\":\"install\",\"version\":10300,\"retry\":1}",
    "{\"cmd\":\"install\",\"version\":10300,\"retry\":\"true\"}",
    "{\"cmd\":\"install\",\"version\":10300,\"retry\":True}",
    "{\"cmd\":\"install\",\"version\":10300,\"retry\":truex}",
    "{\"cmd\":\"install\",\"version\":10300,\"retry\":true,\"retry\":true}",
    "{\"cmd\":\"install\",\"version\":10300,\"retry\":}",
    "{\"cmd\":\"install\",\"version\":10300,\"retry\"}",
    "{\"cmd\":\"install\",\"version\":10300,}",
    "{\"cmd\":\"install\",\"retry\":true,\"version\":10300}",
    "{\"cmd\":\"check\",\"retry\":true}",
    "{\"cmd\":\"install\",\"version\":10300,\"retry\":true}}",
    "{\"cmd\":\"install\",\"version\":10300,\"Retry\":true}",
  };
  for (const char* b : BAD) TEST_ASSERT_FALSE_MESSAGE(command(b).has_value(), b);
  // Every truncation of a retry is refused
  const std::string good = "{\"cmd\":\"install\",\"version\":10300,\"retry\":true}";
  for (size_t n = 0; n < good.size(); n++) TEST_ASSERT_FALSE(command(good.substr(0, n)).has_value());
  // It fits a message: the longest version with retry is under ACTION_BODY_MAX
  TEST_ASSERT_LESS_OR_EQUAL(ACTION_BODY_MAX, strlen("{\"cmd\":\"install\",\"version\":999999,\"retry\":true}"));
}

static void test_anything_but_one_exact_command_is_refused() {
  const char* BAD[] = {
    "", "{", "}", "{}", "{\"cmd\":\"check\"", "{\"cmd\":\"check\"}x", "{\"cmd\":\"Check\"}",
    "{\"cmd\":\"check\",\"version\":10300}", "{\"cmd\":\"install\"}", "{\"cmd\":\"install\",\"version\":0}",
    "{\"cmd\":\"install\",\"version\":010300}", "{\"cmd\":\"install\",\"version\":1000000}",
    "{\"cmd\":\"install\",\"version\":4294977596}", "{\"cmd\":\"install\",\"version\":-10300}",
    "{\"cmd\":\"install\",\"version\":10300.0}", "{\"cmd\":\"install\",\"version\":1e4}",
    "{\"cmd\":\"install\",\"version\":\"10300\"}", "{\"cmd\":\"install\",\"version\":10300,\"url\":\"x\"}",
    "{\"cmd\":\"install\",\"url\":\"http://x/\",\"version\":10300}", "{\"version\":10300,\"cmd\":\"install\"}",
    "{\"cmd\":\"install\",\"version\":}", "{\"cmd\":\"install\",\"version\"10300}", "{\"cmd\":check}",
    "{\"action\":\"feed\"}", "{\"cmd\":\"checks\"}", "{\"cmd\":\"install\",\"version\":10300}}",
  };
  for (const char* b : BAD) TEST_ASSERT_FALSE_MESSAGE(command(b).has_value(), b);
  // Every truncation of a good install command, and every byte changed to a few others
  const std::string good = "{\"cmd\":\"install\",\"version\":10300}";
  for (size_t n = 0; n < good.size(); n++) TEST_ASSERT_FALSE(command(good.substr(0, n)).has_value());
  for (size_t i = 0; i < good.size(); i++) {
    for (char x : {'\0', '"', '9', 'z', '\x80'}) {
      std::string bad = good;
      if (bad[i] == x) continue;
      bad[i] = x;
      const std::optional<UpdateCommand> c = command(bad);
      // Only a changed digit of the version may still parse, and then as that version
      if (c) TEST_ASSERT_TRUE(i >= good.find("10300") && i < good.find("10300") + 5 && c->kind == UpdateCommand::Install);
    }
  }
  // A megabyte of digits ends in a refusal, not a wrap
  TEST_ASSERT_FALSE(command("{\"cmd\":\"install\",\"version\":" + std::string(1 << 20, '9') + "}").has_value());
}

static void test_a_command_message_is_handed_over_and_queues_no_action() {
  ActionQueue q;
  Posted p = message(q, "tama/k7m2qz9x/action", "{\"cmd\":\"install\",\"version\":10300}");
  TEST_ASSERT_EQUAL(202, p.status);
  TEST_ASSERT_TRUE(p.command && p.command->kind == UpdateCommand::Install && p.command->version == 10300);
  TEST_ASSERT_FALSE(p.command->retry);
  TEST_ASSERT_FALSE(p.action.has_value());
  TEST_ASSERT_TRUE(q.empty());
  p = message(q, "tama/k7m2qz9x/action", "{\"cmd\":\"check\"}");
  TEST_ASSERT_TRUE(p.status == 202 && p.command && p.command->kind == UpdateCommand::Check);
  TEST_ASSERT_EQUAL(404, message(q, "tama/k7m2qz9x/state", "{\"cmd\":\"check\"}").status);
  TEST_ASSERT_EQUAL(413, message(q, "tama/k7m2qz9x/action", "{\"cmd\":\"check\"" + std::string(60, ' ') + "}").status);
  p = message(q, "tama/k7m2qz9x/action", "{\"cmd\":\"install\",\"version\":0}");
  TEST_ASSERT_TRUE(p.status == 400 && !p.command);
  // POST /api/action, the Stick's own Wi-Fi, never takes a firmware command
  TEST_ASSERT_EQUAL(400, postAction(q, "{\"cmd\":\"check\"}", 15).status);
}

static void test_a_message_on_another_topic_queues_nothing() {
  ActionQueue q;
  TEST_ASSERT_EQUAL(404, message(q, "tama/k7m2qz9x/state", "{\"action\":\"feed\"}").status);
  TEST_ASSERT_EQUAL(404, message(q, "tama/otherid1/action", "{\"action\":\"feed\"}").status);
  TEST_ASSERT_EQUAL(404, message(q, "tama/k7m2qz9x/action/x", "{\"action\":\"feed\"}").status);
  TEST_ASSERT_TRUE(q.empty());
}

static void test_retries_wait_15_s_then_double_up_to_10_min() {
  const uint32_t WANT[] = {15000, 30000, 60000, 120000, 240000, 480000, 600000, 600000};
  for (uint8_t n = 1; n <= 8; n++) TEST_ASSERT_EQUAL_UINT32(WANT[n - 1], retryDelayMs(n));
  TEST_ASSERT_EQUAL_UINT32(600000, retryDelayMs(UINT8_MAX));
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
  RUN_TEST(test_a_good_setup_is_decoded_field_by_field);
  RUN_TEST(test_each_missing_field_is_refused_by_name);
  RUN_TEST(test_every_field_at_its_longest_fits_and_one_byte_more_gets_413);
  RUN_TEST(test_a_wifi_name_over_32_bytes_is_refused);
  RUN_TEST(test_each_field_keeps_to_its_length);
  RUN_TEST(test_a_malformed_form_is_refused);
  RUN_TEST(test_the_time_zone_must_look_like_a_posix_one);
  RUN_TEST(test_an_m8_wifi_on_loads_as_local);
  RUN_TEST(test_each_mode_change_leaves_one_mode_running);
  RUN_TEST(test_the_settings_item_steps_off_local_online_and_back);
  RUN_TEST(test_the_topics_are_named_after_the_id);
  RUN_TEST(test_the_state_json_is_the_pet_json_plus_the_firmware_at_and_the_inbox);
  RUN_TEST(test_the_longest_state_fits_and_a_short_buffer_is_never_overrun);
  RUN_TEST(test_an_action_message_goes_through_the_post_parser);
  RUN_TEST(test_a_message_on_another_topic_queues_nothing);
  RUN_TEST(test_check_and_install_commands_parse);
  RUN_TEST(test_an_install_may_ask_to_retry_with_exactly_true);
  RUN_TEST(test_anything_but_one_exact_command_is_refused);
  RUN_TEST(test_a_command_message_is_handed_over_and_queues_no_action);
  RUN_TEST(test_retries_wait_15_s_then_double_up_to_10_min);
  return UNITY_END();
}
