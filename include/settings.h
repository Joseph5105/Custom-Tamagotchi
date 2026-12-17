#pragma once
#include <stdint.h>
#include <optional>

// The levels each setting steps through.
static constexpr uint8_t BRIGHTNESS_PCT[] = {20, 40, 60, 80, 100};
static constexpr uint8_t VOLUME_VALUES[]  = {0, 64, 128, 255};
static constexpr const char* VOLUME_NAMES[] = {"Off", "Low", "Med", "High"};
static constexpr int NUM_BRIGHTNESS = sizeof(BRIGHTNESS_PCT) / sizeof(BRIGHTNESS_PCT[0]);
static constexpr int NUM_VOLUME     = sizeof(VOLUME_VALUES) / sizeof(VOLUME_VALUES[0]);

// What the radio does (ARCHITECTURE.md section 14). Local is the Stick's own WPA2 network and its
// page at 192.168.4.1. Online joins the home Wi-Fi. Settings' Net item steps through them in order.
enum class WifiMode : uint8_t { Off, Local, Online };
static constexpr const char* WIFI_MODE_NAMES[]  = {"off", "local", "online"};  // [state] wifi=
static constexpr const char* WIFI_MODE_LABELS[] = {"Off", "Local", "Online"};  // the Settings item
static constexpr int NUM_WIFI_MODES = sizeof(WIFI_MODE_NAMES) / sizeof(WIFI_MODE_NAMES[0]);
static_assert(NUM_WIFI_MODES == static_cast<int>(WifiMode::Online) + 1, "one name per WifiMode");

constexpr WifiMode nextWifiMode(WifiMode m) {
  return static_cast<WifiMode>((static_cast<uint8_t>(m) + 1) % NUM_WIFI_MODES);
}

// User-adjustable settings. storage.h loads and saves them.
struct Settings {
  uint8_t brightnessLevel;  // index into BRIGHTNESS_PCT
  uint8_t volumeLevel;      // index into VOLUME_VALUES and VOLUME_NAMES
  WifiMode wifi;
};

static constexpr Settings DEFAULT_SETTINGS = {3, 2, WifiMode::Off};  // 80% brightness, Med volume

// The Wi-Fi mode a Stick saved. `saved` is the "wifimode" key. `m8` is M8's "wifi" key, a bool
// whose true meant the access point, which is Local now. Each is empty when the key is missing.
constexpr WifiMode savedWifiMode(std::optional<uint8_t> saved, std::optional<bool> m8) {
  if (saved) return *saved < NUM_WIFI_MODES ? static_cast<WifiMode>(*saved) : DEFAULT_SETTINGS.wifi;
  if (m8) return *m8 ? WifiMode::Local : WifiMode::Off;
  return DEFAULT_SETTINGS.wifi;
}

extern Settings settings;

void applySettings();    // push brightness, volume and Wi-Fi to the hardware
