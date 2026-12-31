#pragma once
#include <stdint.h>
#include <optional>
#include "i18n.h"

// The levels each setting steps through.
static constexpr uint8_t BRIGHTNESS_PCT[] = {20, 40, 60, 80, 100};
static constexpr uint8_t VOLUME_VALUES[]  = {0, 64, 128, 255};
static constexpr const char* VOLUME_NAMES[] = {"Off", "Low", "Med", "High"};  // [state] vol=
static constexpr Str VOLUME_LABELS[] = {Str::VolumeOff, Str::VolumeLow, Str::VolumeMed, Str::VolumeHigh};  // on screen
static constexpr int NUM_BRIGHTNESS = sizeof(BRIGHTNESS_PCT) / sizeof(BRIGHTNESS_PCT[0]);
static constexpr int NUM_VOLUME     = sizeof(VOLUME_VALUES) / sizeof(VOLUME_VALUES[0]);

enum class WifiMode : uint8_t { Off, Local, Online };
static constexpr const char* WIFI_MODE_NAMES[]  = {"off", "local", "online"};
static constexpr Str WIFI_MODE_LABELS[] = {Str::WifiOff, Str::WifiLocal, Str::WifiOnline};  // on screen
static constexpr int NUM_WIFI_MODES = sizeof(WIFI_MODE_NAMES) / sizeof(WIFI_MODE_NAMES[0]);
static_assert(NUM_WIFI_MODES == static_cast<int>(WifiMode::Online) + 1, "one name per WifiMode");
static_assert(sizeof(WIFI_MODE_LABELS) / sizeof(WIFI_MODE_LABELS[0]) == NUM_WIFI_MODES, "one label per WifiMode");
static_assert(sizeof(VOLUME_LABELS) / sizeof(VOLUME_LABELS[0]) == NUM_VOLUME, "one label per volume");

constexpr WifiMode nextWifiMode(WifiMode m) {
  return static_cast<WifiMode>((static_cast<uint8_t>(m) + 1) % NUM_WIFI_MODES);
}

// User-adjustable settings. storage.h loads and saves them.
struct Settings {
  uint8_t brightnessLevel;  // index into BRIGHTNESS_PCT
  uint8_t volumeLevel;      // index into VOLUME_VALUES and VOLUME_NAMES
  WifiMode wifi;
  Lang lang;                // the language every screen draws in
};

// 80% brightness, Low volume, English
static constexpr Settings DEFAULT_SETTINGS = {3, 1, WifiMode::Off, Lang::En};

constexpr WifiMode savedWifiMode(std::optional<uint8_t> wifimodeKey, std::optional<bool> m8WifiKey) {
  if (wifimodeKey) return *wifimodeKey < NUM_WIFI_MODES ? static_cast<WifiMode>(*wifimodeKey) : DEFAULT_SETTINGS.wifi;
  if (m8WifiKey) return *m8WifiKey ? WifiMode::Local : WifiMode::Off;
  return DEFAULT_SETTINGS.wifi;
}

// The NVS key "lang", one byte. No key (a Stick from before the setting) or a value no Lang has
// gives English.
constexpr Lang savedLang(std::optional<uint8_t> langKey) {
  return langKey && *langKey < NUM_LANGS ? static_cast<Lang>(*langKey) : DEFAULT_SETTINGS.lang;
}

extern Settings settings;

// The string in the language the Settings hold (include/strings.def)
inline const char* tr(Str s) { return tr(s, settings.lang); }

void applySettings();    // push brightness, volume and Wi-Fi to the hardware
