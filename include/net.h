#pragma once
#include <stddef.h>
#include <stdint.h>
#include <optional>
#include "pet.h"
#include "settings.h"

// The radio (ARCHITECTURE.md sections 12 and 14). Local: the Stick runs its own WPA2 access point,
// Tamagotchi-XXXX, and a web server at 192.168.4.1 that main runs from its loop. Online: the Stick
// joins the home Wi-Fi saved by the setup form and sets the clock over NTP. net reads the pet and
// queues actions. It never changes the pet: main applies each queued action and each NTP time.

// Runs one mode and stops the others. Off stops the radio and frees its memory. Asking for the
// mode that runs does nothing.
void netSet(WifiMode mode);
void netUpdate();                       // every loop: answer at most one web request, or move a join on
std::optional<Action>   netNextAction();  // the oldest queued web action, for main to apply
std::optional<uint32_t> netNtpTime();     // a fresh NTP time in the clock's terms, once per sync

WifiMode    netMode();      // the mode running. A Local that failed to start is Off
const char* netName();      // the Stick's name, Tamagotchi-XXXX from the MAC address
const char* netPassword();  // Local: the access point's WPA2 password, made once per Stick
const char* netIp();        // the Stick's address, or "none"
int         netStations();  // Local: phones and laptops joined right now
const char* netHome();      // Online: the home Wi-Fi's name, "" when none is saved
const char* netStatus();    // Online: "not set up", "joining", "joined" or "retry in 25 s"
const char* netProblem();   // Online: why the last join failed ("not found", "bad password",
                            // "no answer", "failed"), or "" since the last success

// POST /api/action with this body, as if it came over Wi-Fi (the test hook's w). Returns the status.
int netPost(const char* body, size_t size);
// POST /api/setup with this body, as if it came over Wi-Fi (the test hook's h). Returns the status.
int netPostSetup(const char* body, size_t size);

// What a mode change does: stop what runs, then start the mode wanted, so two never run at once.
struct RadioPlan {
  bool stop;       // stop the radio and the mode it runs
  WifiMode start;  // then start this one. Off starts nothing
};
constexpr RadioPlan wifiPlan(WifiMode running, WifiMode wanted) {
  if (running == wanted) return {false, WifiMode::Off};
  return {running != WifiMode::Off, wanted};
}
