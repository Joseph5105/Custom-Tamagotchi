#pragma once
#include <stddef.h>
#include <stdint.h>
#include <optional>
#include "pet.h"
#include "settings.h"
#include "web_api.h"

// The radio (ARCHITECTURE.md sections 12, 14 and 15). Local: the Stick runs its own WPA2 access
// point, Tamagotchi-XXXX, and a web server at 192.168.4.1 that main runs from its loop. Online: the Stick
// joins the home Wi-Fi saved by the setup form, sets the clock over NTP, and links to the MQTT
// broker saved with it: it publishes the pet and takes actions from tama/<id>/action. net reads the
// pet and queues actions. It never changes the pet: main applies each queued action and NTP time.

// Runs one mode and stops the others. Off stops the radio and frees its memory. Asking for the
// mode that runs does nothing.
void netSet(WifiMode mode);
void netUpdate();                       // every loop: move the web request on without waiting, or a join
std::optional<Action>   netNextAction();  // the oldest queued web action, for main to apply
std::optional<uint32_t> netNtpTime();     // a fresh NTP time in the clock's terms, once per sync
std::optional<UpdateCommand> netNextCommand();  // the last firmware command from the broker, once
// Online: drops the broker link so the update's TLS session runs alone (ARCHITECTURE.md section 16).
// `sayOffline` publishes "0" first, as leaving Online does. It connects again at the next loop.
void netPauseLink(bool sayOffline);
bool netJoined();           // Online, and joined to the home Wi-Fi
// setup(), for an update before the canvas: starts Online and waits up to `timeoutMs` for the join,
// with the broker held off so the download's TLS session runs alone. netReleaseLink() lets the
// broker connect again.
bool netJoinForUpdate(uint32_t timeoutMs);
void netReleaseLink();
#ifdef TAMA_TEST_HOOK
void netFailNextJoin();     // the test hook's J: the next join fails, even after a restart
#endif

WifiMode    netMode();      // the mode running. A Local that failed to start is Off
const char* netName();      // the Stick's name, Tamagotchi-XXXX from the MAC address
const char* netPassword();  // Local: the access point's WPA2 password, made once per Stick
// Local only: a new access point password, saved, for New Wi-Fi password in Settings. The access
// point starts again with it, so every phone must join again. Nothing in Off or Online.
const char* netNewPassword();
const char* netIp();        // the Stick's address, or "none"
int         netStations();  // Local: phones and laptops joined right now
const char* netHome();      // Online: the home Wi-Fi's name, "" when none is saved
// Online: where the join is, and why the last one failed (None since the last success). The
// Settings screen draws them in its language. Serial prints netStatusText() and NET_PROBLEM_NAMES.
enum class NetStatus : uint8_t { None, NotSetUp, Joining, Joined, Retry };
enum class NetProblem : uint8_t { None, NotFound, BadPassword, NoAnswer, Failed };
constexpr const char* NET_PROBLEM_NAMES[] = {"", "not found", "bad password", "no answer", "failed"};
static_assert(sizeof(NET_PROBLEM_NAMES) / sizeof(NET_PROBLEM_NAMES[0]) == static_cast<int>(NetProblem::Failed) + 1,
              "one name per NetProblem");
NetStatus   netStatus();
uint32_t    netRetryS();      // Retry: the seconds to the next try
const char* netStatusText();  // English: "not set up", "joining", "joined" or "retry in 25 s"
NetProblem  netProblem();
const char* netLink();      // the broker link: "off" (not joined, or no broker saved), "wait" or "up"
// A timer wake's check-in (ARCHITECTURE.md section 14) still has something to do: the join or the
// broker's first connect is under way, or the link came up under a second ago, or an action or a
// new state is still on its way. False once a join or connect fails, so a Stick with no network
// sleeps again at once.
bool netCheckingIn();

// POST /api/action with this body, as if it came over Wi-Fi (the test hook's w). Returns the status.
int netPost(const char* body, size_t size);
// POST /api/setup with this body, as if it came over Wi-Fi (the test hook's h). Returns the status.
int netPostSetup(const char* body, size_t size);

// A setup posted from the page waits for the Stick's A (ARCHITECTURE.md section 15). main shows the
// question over any screen while one waits. netUpdate() throws it away after 60 s.
bool     netSetupWaiting();
uint32_t netSetupLeftMs();             // 0 when none waits
void     netSetupShow();               // the question is on screen: from the next loop, A and B count
bool     netSetupShown();              // false for each new setup until netSetupShow()
void     netSetupAnswer(bool save);    // A saves it, B throws it away. Either way RAM forgets it
// A message on tama/<id>/action with this payload, as if the broker sent it (the test hook's q).
int netMqttMessage(const char* payload, size_t size);
// A message on tama/<id>/msg, a note's or a voice's chunk, as if the broker sent it (the test hook's v).
int netMsg(const uint8_t* payload, size_t size);

// The wait after `failures` failed tries in a row, for a Wi-Fi join and for the broker alike:
// 15 s, then 30 s, doubling up to 10 min.
constexpr uint32_t RETRY_FIRST_MS = 15000;
constexpr uint32_t RETRY_MAX_MS = 600000;
constexpr uint32_t retryDelayMs(uint8_t failures) {
  const uint8_t doublings = failures <= 1 ? 0 : failures - 1 > 6 ? 6 : failures - 1;
  return (RETRY_FIRST_MS << doublings) < RETRY_MAX_MS ? RETRY_FIRST_MS << doublings : RETRY_MAX_MS;
}

// What a mode change does: stop what runs, then start the mode wanted, so two never run at once.
struct RadioPlan {
  bool stop;
  WifiMode start;
};
constexpr RadioPlan wifiPlan(WifiMode running, WifiMode wanted) {
  if (running == wanted) return {false, WifiMode::Off};
  return {running != WifiMode::Off, wanted};
}
