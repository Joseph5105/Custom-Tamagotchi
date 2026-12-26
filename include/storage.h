#pragma once
#include <stdint.h>
#include <optional>
#include "pet.h"
#include "web_api.h"

// Everything kept in flash, in NVS namespace "tama" (ARCHITECTURE.md section 10).
// storage reads and writes. main and the screens decide when. The pet, "held" and "fwfloor" are
// also copied to the save mirror (include/save_mirror.h) each time one of them is written, and
// loadPet() brings them back from it after an NVS wipe.

// Brightness, volume and the Wi-Fi mode, keys "bright", "volume" and "wifimode" (defaults if not saved).
void loadSettings();
void saveSettings();

// The home Wi-Fi and broker from the setup form, keys "homessid", "homepass", "mqtthost",
// "mqttuser", "mqttpass" and "tz". loadHomeSetup() returns false when no home Wi-Fi is saved.
bool loadHomeSetup(HomeSetup& out);
void saveHomeSetup(const HomeSetup& setup);

// Text that net makes once per Stick: the Wi-Fi password, key "wifipass", and the MQTT id, key
// "mqttid". load returns its length, 0 if none.
size_t loadText(const char* key, char* out, size_t cap);
void   saveText(const char* key, const char* text);

// The update's numbers (ARCHITECTURE.md section 16): "fwfloor", the highest version this Stick has
// run, written only upward, "fwtry", the version installed and not yet started, and "fwfail", one
// that was installed but didn't start. load returns 0 for a missing key. Saving 0 removes the key.
uint32_t loadNumber(const char* key);
void     saveNumber(const char* key, uint32_t value);

// The number 1 while the pet is a new egg still held in its box, so it lives no time until the
// first press or phone action (ARCHITECTURE.md section 10). Not in PetState, so the save keeps its
// version and a firmware before the held egg still reads it.
constexpr char HELD_KEY[] = "held";

enum class SaveResult : uint8_t { Unchanged, Written, Failed };

// Empty: no save, or one that is damaged or unknown. First, when NVS has neither "pet" nor "petold",
// the mirror's newest pet, held and floor are written back to NVS. A save this firmware can't read is first
// copied to "petold", unless petold holds one already. A petold this firmware reads comes back
// instead of "pet": it is written as "pet", not held, and petold is removed.
std::optional<PetState> loadPet();
SaveResult              savePet(const PetState& s);  // key "pet". Writes only when it changed

#ifdef TAMA_TEST_HOOK
// Test hooks X and O: rewrites the version byte of the save under `key` ("pet" or "petold") and
// its CRC, as a firmware of that save version would have written it. false: no such save.
bool testSaveVersion(const char* key, uint8_t version);
#endif
