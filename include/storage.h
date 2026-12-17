#pragma once
#include <stdint.h>
#include <optional>
#include "pet.h"
#include "web_api.h"

// Everything kept in flash, in NVS namespace "tama" (ARCHITECTURE.md section 10).
// storage reads and writes. main and the screens decide when.

// Brightness, volume and the Wi-Fi mode, keys "bright", "volume" and "wifimode" (defaults if not
// saved). M8 kept Wi-Fi as a bool under "wifi": the first load moves it to "wifimode" and removes it.
void loadSettings();
void saveSettings();

// The home Wi-Fi and broker from the setup form, keys "homessid", "homepass", "mqtthost",
// "mqttuser", "mqttpass" and "tz". loadHomeSetup() returns false when no home Wi-Fi is saved.
bool loadHomeSetup(HomeSetup& out);
void saveHomeSetup(const HomeSetup& setup);

// The Wi-Fi password, key "wifipass", made once per Stick by net. Returns its length, 0 if none.
size_t loadWifiPassword(char* out, size_t cap);
void   saveWifiPassword(const char* password);

enum class SaveResult : uint8_t { Unchanged, Written, Failed };

std::optional<PetState> loadPet();          // empty: no save, or one that is damaged or unknown
SaveResult              savePet(const PetState& s);  // key "pet". Writes only when it changed
