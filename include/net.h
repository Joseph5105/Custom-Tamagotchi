#pragma once
#include <stddef.h>
#include <optional>
#include "pet.h"

// The Wi-Fi companion app (ARCHITECTURE.md section 12). The Stick runs its own WPA2 access point,
// Tamagotchi-XXXX, and a web server at 192.168.4.1 that main runs from its loop. net reads the
// pet and queues actions. It never changes the pet: main applies each queued action.

// Turns the access point and the server on or off. Off stops the radio and frees its memory.
// Doing what is already done does nothing. Returns whether it is on now.
bool netSet(bool on);
void netUpdate();                       // every loop: answer at most one web request
std::optional<Action> netNextAction();  // the oldest queued web action, for main to apply

bool        netOn();
const char* netName();      // the access point's name, Tamagotchi-XXXX from the MAC address
const char* netPassword();  // its WPA2 password, made once per Stick. Valid while on
const char* netIp();        // "192.168.4.1" while on, "none" while off
int         netStations();  // phones and laptops joined right now

// POST /api/action with this body, as if it came over Wi-Fi (the test hook's w). Returns the status.
int netPost(const char* body, size_t size);
