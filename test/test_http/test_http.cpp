#include <string.h>
#include <string>
#include <unity.h>
#include "web_api.h"

// The web server's checks and replies (ARCHITECTURE.md section 15): what a request from the
// Stick's own page gets, and what a page on another site, a DNS rebinding, or a slow or lying
// client gets.

void setUp() {}
void tearDown() {}

constexpr const char* GOOD_SETUP = "ssid=Home&pass=hunter2hunter2&host=b.example&user=stick&key=k&tz=UTC0";

// A request as the Stick's page sends it, with `extra` header lines (each ending in CRLF) added
// and any header named in `drop` left out.
static std::string request(const char* line, const std::string& extra = "", const std::string& drop = "") {
  std::string head = std::string(line) + "\r\n";
  const char* const HEADERS[] = {"Host: 192.168.4.1", "User-Agent: Mozilla/5.0 (iPhone)", "Accept: */*"};
  for (const char* h : HEADERS) {
    if (drop.empty() || strncmp(h, drop.c_str(), drop.size()) != 0) head += std::string(h) + "\r\n";
  }
  head += extra;
  return head.substr(0, head.size() - 2);  // parseHead() gets the head without the blank line's CRLF
}

static std::string actionPost(const std::string& extra, const char* body = "{\"action\":\"feed\"}") {
  return request("POST /api/action HTTP/1.1", "Content-Length: " + std::to_string(strlen(body)) + "\r\n" + extra);
}

static std::string setupPost(const std::string& extra, const char* body = GOOD_SETUP) {
  return request("POST /api/setup HTTP/1.1", "Content-Length: " + std::to_string(strlen(body)) + "\r\n" +
                 "Content-Type: application/x-www-form-urlencoded\r\n" + extra);
}

static RequestHead parsed(const std::string& head) {
  const std::optional<RequestHead> h = parseHead(head.data(), head.size());
  TEST_ASSERT_TRUE_MESSAGE(h.has_value(), head.c_str());
  return *h;
}

// The status checkHead() gives the head, or 0 when it passes.
static int checked(const std::string& head) {
  const std::optional<Reply> r = checkHead(parsed(head));
  return r ? r->status : 0;
}

struct Server {
  ActionQueue queue;
  SetupPrompt prompt;
  PetState pet = petNew(1000000);
  uint32_t nowMs = 5000;

  // The whole request, as net.cpp serves it: the checks, then the body.
  Reply serve(const std::string& head, const char* body = "") {
    const RequestHead h = parsed(head);
    if (std::optional<Reply> refused = checkHead(h)) return *refused;
    Stick stick{queue, prompt, pet, nowMs};
    return answer(h, body, h.method == Method::Post ? size_t(h.length) : 0, stick);
  }
};

static void test_the_sticks_own_page_gets_every_route() {
  Server s;
  TEST_ASSERT_EQUAL(200, s.serve(request("GET / HTTP/1.1")).status);
  TEST_ASSERT_EQUAL(static_cast<int>(Body::Page), static_cast<int>(s.serve(request("GET / HTTP/1.1")).body));
  TEST_ASSERT_EQUAL(static_cast<int>(Body::Script), static_cast<int>(s.serve(request("GET /app.js HTTP/1.1")).body));
  const Reply pet = s.serve(request("GET /api/pet?t=1 HTTP/1.1"));
  TEST_ASSERT_EQUAL(200, pet.status);
  TEST_ASSERT_EQUAL_STRING_LEN("{\"stage\":\"Egg\"", pet.json, 14);
  const Reply fed = s.serve(actionPost("Content-Type: application/json\r\nOrigin: http://192.168.4.1\r\n"),
                            "{\"action\":\"feed\"}");
  TEST_ASSERT_EQUAL(202, fed.status);
  TEST_ASSERT_EQUAL_STRING("{\"queued\":\"feed\"}", fed.json);
  TEST_ASSERT_EQUAL(static_cast<int>(Action::Feed), static_cast<int>(*s.queue.pop()));
  TEST_ASSERT_EQUAL(202, s.serve(setupPost("X-Tama: 1\r\nOrigin: http://192.168.4.1\r\n"), GOOD_SETUP).status);
}

static void test_a_host_other_than_the_sticks_address_gets_421() {
  TEST_ASSERT_EQUAL(0, checked(request("GET /api/pet HTTP/1.1")));
  TEST_ASSERT_EQUAL(0, checked(request("GET /api/pet HTTP/1.1", "", "Host") + "\r\nhost:  192.168.4.1:80 "));
  for (const char* host : {"evil.example", "192.168.4.10", "192.168.4.1.evil.example", "192.168.4.1:8080",
                           "x192.168.4.1", "", "192.168.4.1:80x"}) {
    TEST_ASSERT_EQUAL_MESSAGE(421, checked(request("GET /api/pet HTTP/1.1", "", "Host") + "\r\nHost: " + host), host);
  }
  TEST_ASSERT_EQUAL(421, checked(request("GET /api/pet HTTP/1.1", "", "Host")));                         // none
  TEST_ASSERT_EQUAL(421, checked(request("GET /api/pet HTTP/1.1", "Host: 192.168.4.1\r\n")));            // twice
  TEST_ASSERT_EQUAL(421, checked(request("GET /api/pet HTTP/1.1", "Host: evil.example\r\n")));           // twice
  Server s;  // a rebinding page that gets past the Host check could post too: it never does
  TEST_ASSERT_EQUAL(421, s.serve(request("POST /api/action HTTP/1.1", "", "Host") +
                                 "\r\nHost: evil.example\r\nContent-Type: application/json\r\nContent-Length: 17",
                                 "{\"action\":\"feed\"}").status);
  TEST_ASSERT_TRUE(s.queue.empty());
}

static void test_a_post_from_another_origin_gets_403_and_changes_nothing() {
  Server s;
  for (const char* origin : {"http://evil.example", "null", "https://192.168.4.1", "http://192.168.4.1:80",
                             "http://192.168.4.1.evil.example", "HTTP://192.168.4.1", ""}) {
    const std::string line = std::string("Origin: ") + origin + "\r\n";
    TEST_ASSERT_EQUAL_MESSAGE(403, s.serve(actionPost("Content-Type: application/json\r\n" + line),
                                           "{\"action\":\"feed\"}").status, origin);
    TEST_ASSERT_EQUAL_MESSAGE(403, s.serve(setupPost("X-Tama: 1\r\n" + line), GOOD_SETUP).status, origin);
  }
  // Two Origins get 403 whatever they say, so neither the first nor the last can win.
  for (const char* origins : {"Origin: http://192.168.4.1\r\nOrigin: http://evil.example\r\n",
                              "Origin: http://evil.example\r\nOrigin: http://192.168.4.1\r\n",
                              "Origin: http://192.168.4.1\r\nOrigin: http://192.168.4.1\r\n"}) {
    TEST_ASSERT_EQUAL_MESSAGE(403, s.serve(actionPost(std::string("Content-Type: application/json\r\n") + origins),
                                           "{\"action\":\"feed\"}").status, origins);
    TEST_ASSERT_EQUAL_MESSAGE(403, s.serve(setupPost(std::string("X-Tama: 1\r\n") + origins), GOOD_SETUP).status,
                              origins);
  }
  TEST_ASSERT_TRUE(s.queue.empty());
  TEST_ASSERT_FALSE(s.prompt.waiting());
  // No Origin (curl, the test hook) and the Stick's own both pass. A GET from anywhere still
  // reads, since only the Host check stands between another site and the pet.
  TEST_ASSERT_EQUAL(0, checked(actionPost("Content-Type: application/json\r\n")));
  TEST_ASSERT_EQUAL(0, checked(request("GET /api/pet HTTP/1.1", "Origin: http://evil.example\r\n")));
}

static void test_an_action_needs_a_json_content_type() {
  for (const char* type : {"application/json", "application/json; charset=utf-8", "Application/JSON",
                           " application/json ;charset=UTF-8"}) {
    TEST_ASSERT_EQUAL_MESSAGE(0, checked(actionPost(std::string("Content-Type: ") + type + "\r\n")), type);
  }
  Server s;
  for (const char* type : {"text/plain", "application/x-www-form-urlencoded", "multipart/form-data; boundary=x",
                           "application/jsonx", "text/plain; application/json", ""}) {
    TEST_ASSERT_EQUAL_MESSAGE(415, s.serve(actionPost(std::string("Content-Type: ") + type + "\r\n"),
                                           "{\"action\":\"feed\"}").status, type);
  }
  TEST_ASSERT_EQUAL(415, checked(actionPost("")));  // none at all, as a text/plain form can send
  TEST_ASSERT_EQUAL(415, checked(actionPost("Content-Type: application/json\r\nContent-Type: text/plain\r\n")));
  TEST_ASSERT_TRUE(s.queue.empty());
}

static void test_a_setup_needs_x_tama_1() {
  Server s;
  TEST_ASSERT_EQUAL(403, s.serve(setupPost(""), GOOD_SETUP).status);
  for (const char* value : {"0", "true", "11", ""}) {
    TEST_ASSERT_EQUAL_MESSAGE(403, s.serve(setupPost(std::string("X-Tama: ") + value + "\r\n"), GOOD_SETUP).status, value);
  }
  TEST_ASSERT_EQUAL(403, checked(setupPost("X-Tama: 1\r\nX-Tama: 1\r\n")));
  TEST_ASSERT_FALSE(s.prompt.waiting());
  TEST_ASSERT_EQUAL(0, checked(setupPost("x-tama:1\r\n")));
}

static void test_content_length_must_be_digits_that_fit_the_route() {
  const std::string json = "Content-Type: application/json\r\n";
  const std::string action = request("POST /api/action HTTP/1.1", json) + "\r\nContent-Length: ";
  TEST_ASSERT_EQUAL(411, checked(request("POST /api/action HTTP/1.1", json)));
  for (const char* bad : {"-1", "-0", "+5", "abc", "1e3", "0x10", "4294967313", "99999999999999999999", "", "1 2"}) {
    TEST_ASSERT_EQUAL_MESSAGE(400, checked(action + bad), bad);
  }
  TEST_ASSERT_EQUAL(0, checked(action + "64"));
  TEST_ASSERT_EQUAL(413, checked(action + "65"));
  TEST_ASSERT_EQUAL(413, checked(action + "999999999"));
  TEST_ASSERT_EQUAL(400, checked(action + "17\r\nContent-Length: 17"));
  TEST_ASSERT_EQUAL(400, checked(action + "17\r\nTransfer-Encoding: chunked"));
  const std::string setup = request("POST /api/setup HTTP/1.1", "X-Tama: 1\r\n") + "\r\nContent-Length: ";
  TEST_ASSERT_EQUAL(0, checked(setup + std::to_string(SETUP_BODY_MAX)));
  TEST_ASSERT_EQUAL(413, checked(setup + std::to_string(SETUP_BODY_MAX + 1)));
}

static void test_a_wrong_method_gets_405_with_allow_and_no_cors_header() {
  const struct { const char* line; const char* allow; } CASES[] = {
    {"OPTIONS /api/action HTTP/1.1", "POST"}, {"OPTIONS /api/setup HTTP/1.1", "POST"},
    {"GET /api/action HTTP/1.1", "POST"}, {"POST /api/pet HTTP/1.1", "GET"}, {"DELETE / HTTP/1.1", "GET"},
    {"PUT /api/setup HTTP/1.1", "POST"}};
  for (const auto& c : CASES) {
    const std::optional<Reply> r = checkHead(parsed(request(c.line, "Origin: http://evil.example\r\n"
                                                            "Access-Control-Request-Method: POST\r\n")));
    TEST_ASSERT_TRUE_MESSAGE(r.has_value(), c.line);
    TEST_ASSERT_EQUAL_MESSAGE(405, r->status, c.line);
    char head[REPLY_HEAD_MAX];
    TEST_ASSERT_TRUE(replyHead(*r, strlen(r->json), head, sizeof(head)) > 0);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(head, (std::string("\r\nAllow: ") + c.allow + "\r\n").c_str()), head);
    TEST_ASSERT_NULL_MESSAGE(strstr(head, "Access-Control"), head);
  }
  TEST_ASSERT_EQUAL(404, checked(request("GET /nope HTTP/1.1")));
  TEST_ASSERT_EQUAL(404, checked(request("GET /api/pet/ HTTP/1.1")));
}

static void test_a_head_that_isnt_http_is_refused() {
  for (const std::string& head : {std::string("GET / HTTP/2.0\r\nHost: 192.168.4.1"), std::string("get / HTTP/1.1"),
                                  std::string("GET nope HTTP/1.1"), std::string("GET  / HTTP/1.1"),
                                  std::string("GET /"), std::string(""), std::string("\x16\x03\x01"),
                                  request("GET / HTTP/1.1", "no colon here\r\n"),
                                  request("GET / HTTP/1.1", "X-A: 1\r\n folded: 2\r\n"),
                                  request("GET / HTTP/1.1", ": empty name\r\n"),
                                  request("GET / HTTP/1.1", "X-A: 1\nHost: 192.168.4.1\r\n")}) {
    TEST_ASSERT_FALSE_MESSAGE(parseHead(head.data(), head.size()).has_value(), head.c_str());
  }
  TEST_ASSERT_TRUE(parseHead("GET / HTTP/1.0", 14).has_value());
}

static void test_a_good_setup_gets_202_and_waits_for_a() {
  Server s;
  const std::string head = setupPost("X-Tama: 1\r\n");
  const Reply r = s.serve(head, GOOD_SETUP);
  TEST_ASSERT_EQUAL(202, r.status);
  TEST_ASSERT_EQUAL_STRING("{\"ok\":true,\"confirm\":\"on the Stick\"}", r.json);
  TEST_ASSERT_TRUE(s.prompt.waiting());
  TEST_ASSERT_EQUAL_UINT32(SetupPrompt::WAIT_MS, s.prompt.leftMs(s.nowMs));
  s.prompt.show();
  const std::optional<HomeSetup> saved = s.prompt.answer(true);
  TEST_ASSERT_TRUE(saved.has_value());
  TEST_ASSERT_EQUAL_STRING("Home", saved->ssid);
  TEST_ASSERT_EQUAL_STRING("hunter2hunter2", saved->pass);
  TEST_ASSERT_EQUAL_STRING("k", saved->brokerPass);
  TEST_ASSERT_FALSE(s.prompt.waiting());
  TEST_ASSERT_FALSE(s.prompt.answer(true).has_value());  // answered once: nothing waits now
  TEST_ASSERT_EQUAL(202, s.serve(head, GOOD_SETUP).status);  // and a new one can
}

static void test_a_second_setup_while_one_waits_gets_409() {
  Server s;
  const std::string head = setupPost("X-Tama: 1\r\n");
  TEST_ASSERT_EQUAL(202, s.serve(head, GOOD_SETUP).status);
  const char* other = "ssid=Other&pass=&host=&user=&key=&tz=UTC0";
  s.nowMs += 1000;
  const Reply r = s.serve(setupPost("X-Tama: 1\r\n", other), other);
  TEST_ASSERT_EQUAL(409, r.status);
  TEST_ASSERT_EQUAL(409, s.serve(setupPost("X-Tama: 1\r\n", "junk"), "junk").status);
  TEST_ASSERT_EQUAL_UINT32(SetupPrompt::WAIT_MS - 1000, s.prompt.leftMs(s.nowMs));  // the wait didn't restart
  s.prompt.show();
  TEST_ASSERT_EQUAL_STRING("Home", s.prompt.answer(true)->ssid);                   // the first one waits on
}

static void test_b_or_60_s_throws_the_setup_away() {
  Server s;
  const std::string head = setupPost("X-Tama: 1\r\n");
  TEST_ASSERT_EQUAL(202, s.serve(head, GOOD_SETUP).status);
  s.prompt.show();
  TEST_ASSERT_FALSE(s.prompt.answer(false).has_value());
  TEST_ASSERT_FALSE(s.prompt.waiting());
  TEST_ASSERT_FALSE(s.prompt.answer(true).has_value());

  s.nowMs = UINT32_MAX - 1000;  // the wait runs across millis() wrapping
  TEST_ASSERT_EQUAL(202, s.serve(head, GOOD_SETUP).status);
  TEST_ASSERT_FALSE(s.prompt.expire(s.nowMs + SetupPrompt::WAIT_MS - 1));
  TEST_ASSERT_EQUAL_UINT32(1, s.prompt.leftMs(s.nowMs + SetupPrompt::WAIT_MS - 1));
  TEST_ASSERT_TRUE(s.prompt.expire(s.nowMs + SetupPrompt::WAIT_MS));
  TEST_ASSERT_FALSE(s.prompt.waiting());
  TEST_ASSERT_EQUAL_UINT32(0, s.prompt.leftMs(s.nowMs + SetupPrompt::WAIT_MS));
  TEST_ASSERT_FALSE(s.prompt.expire(s.nowMs + SetupPrompt::WAIT_MS + 1));  // once
  TEST_ASSERT_FALSE(s.prompt.answer(true).has_value());
}

// main reads the buttons in the same loop that netUpdate() takes a POST. A press in that loop came
// before the question was on screen, so it neither saves nor throws away the setup.
static void test_a_press_before_the_question_shows_does_nothing() {
  Server s;
  const std::string head = setupPost("X-Tama: 1\r\n");
  TEST_ASSERT_EQUAL(202, s.serve(head, GOOD_SETUP).status);
  TEST_ASSERT_FALSE(s.prompt.shown());
  TEST_ASSERT_FALSE(s.prompt.answer(true).has_value());
  TEST_ASSERT_FALSE(s.prompt.answer(false).has_value());
  TEST_ASSERT_TRUE(s.prompt.waiting());
  s.prompt.show();
  TEST_ASSERT_TRUE(s.prompt.shown());
  TEST_ASSERT_EQUAL_STRING("Home", s.prompt.answer(true)->ssid);
  TEST_ASSERT_FALSE(s.prompt.shown());

  // A setup that ran out leaves the next one unshown, so its first draw beeps and a press waits for it.
  TEST_ASSERT_EQUAL(202, s.serve(head, GOOD_SETUP).status);
  s.prompt.show();
  TEST_ASSERT_TRUE(s.prompt.expire(s.nowMs + SetupPrompt::WAIT_MS));
  TEST_ASSERT_FALSE(s.prompt.shown());
  s.prompt.show();  // nothing waits: nothing to show
  TEST_ASSERT_FALSE(s.prompt.shown());
  s.nowMs += SetupPrompt::WAIT_MS;
  TEST_ASSERT_EQUAL(202, s.serve(head, GOOD_SETUP).status);
  TEST_ASSERT_FALSE(s.prompt.shown());
  TEST_ASSERT_FALSE(s.prompt.answer(true).has_value());
  TEST_ASSERT_TRUE(s.prompt.waiting());
}

static void test_a_setup_that_doesnt_parse_never_waits() {
  Server s;
  const char* noTz = "ssid=Home&pass=&host=&user=&key=";
  const Reply r = s.serve(setupPost("X-Tama: 1\r\n", noTz), noTz);
  TEST_ASSERT_EQUAL(400, r.status);
  TEST_ASSERT_EQUAL_STRING("{\"error\":\"missing\",\"field\":\"tz\"}", r.json);
  TEST_ASSERT_EQUAL_STRING("tz missing", r.note);
  TEST_ASSERT_FALSE(s.prompt.waiting());
  const std::string tooLong(SETUP_BODY_MAX + 1, 'x');
  TEST_ASSERT_EQUAL(413, s.prompt.offer(tooLong.data(), tooLong.size(), 0).status);
  TEST_ASSERT_FALSE(s.prompt.waiting());
}

static void test_the_reply_head_names_its_status_length_and_close() {
  Server s;
  const Reply r = s.serve(actionPost("Content-Type: application/json\r\n"), "{\"action\":\"feed\"}");
  char head[REPLY_HEAD_MAX];
  const size_t n = replyHead(r, strlen(r.json), head, sizeof(head));
  TEST_ASSERT_EQUAL_STRING("HTTP/1.1 202 Accepted\r\nContent-Type: application/json\r\nContent-Length: 17\r\n"
                           "Cache-Control: no-store\r\nConnection: close\r\n\r\n", head);
  TEST_ASSERT_EQUAL(strlen(head), n);
  TEST_ASSERT_EQUAL(0, replyHead(r, 17, head, n));  // one byte short: nothing
  const Reply page = s.serve(request("GET / HTTP/1.1"));
  replyHead(page, 3000, head, sizeof(head));
  TEST_ASSERT_NOT_NULL(strstr(head, "Content-Type: text/html; charset=utf-8\r\nContent-Length: 3000\r\n"));
  for (int status : {400, 403, 404, 405, 409, 411, 413, 415, 421, 431, 503}) {
    TEST_ASSERT_NOT_EQUAL(0, strcmp(reasonPhrase(status), "Error"));
  }
}

static void test_a_full_queue_still_answers_503() {
  Server s;
  const std::string head = actionPost("Content-Type: application/json\r\n");
  for (int i = 0; i < ActionQueue::CAPACITY; i++) TEST_ASSERT_EQUAL(202, s.serve(head, "{\"action\":\"feed\"}").status);
  const Reply r = s.serve(head, "{\"action\":\"feed\"}");
  TEST_ASSERT_EQUAL(503, r.status);
  TEST_ASSERT_EQUAL_STRING("{\"error\":\"busy\"}", r.json);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_sticks_own_page_gets_every_route);
  RUN_TEST(test_a_host_other_than_the_sticks_address_gets_421);
  RUN_TEST(test_a_post_from_another_origin_gets_403_and_changes_nothing);
  RUN_TEST(test_an_action_needs_a_json_content_type);
  RUN_TEST(test_a_setup_needs_x_tama_1);
  RUN_TEST(test_content_length_must_be_digits_that_fit_the_route);
  RUN_TEST(test_a_wrong_method_gets_405_with_allow_and_no_cors_header);
  RUN_TEST(test_a_head_that_isnt_http_is_refused);
  RUN_TEST(test_a_good_setup_gets_202_and_waits_for_a);
  RUN_TEST(test_a_second_setup_while_one_waits_gets_409);
  RUN_TEST(test_b_or_60_s_throws_the_setup_away);
  RUN_TEST(test_a_press_before_the_question_shows_does_nothing);
  RUN_TEST(test_a_setup_that_doesnt_parse_never_waits);
  RUN_TEST(test_the_reply_head_names_its_status_length_and_close);
  RUN_TEST(test_a_full_queue_still_answers_503);
  return UNITY_END();
}
