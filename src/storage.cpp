#include <Preferences.h>
#include "save_format.h"
#include "settings.h"
#include "storage.h"

static constexpr const char* NAMESPACE = "tama";

static Preferences prefs;
static SaveBlob onFlash{};  // the pet blob flash holds, as far as this boot knows

void loadSettings() {
  prefs.begin(NAMESPACE, true);  // read-only
  settings.brightnessLevel = prefs.getUChar("bright", settings.brightnessLevel);
  settings.volumeLevel     = prefs.getUChar("volume", settings.volumeLevel);
  settings.wifi            = prefs.getBool("wifi", settings.wifi);
  prefs.end();
  // Guard against bad saved values
  if (settings.brightnessLevel >= NUM_BRIGHTNESS) settings.brightnessLevel = DEFAULT_SETTINGS.brightnessLevel;
  if (settings.volumeLevel >= NUM_VOLUME) settings.volumeLevel = DEFAULT_SETTINGS.volumeLevel;
}

void saveSettings() {
  prefs.begin(NAMESPACE, false);
  prefs.putUChar("bright", settings.brightnessLevel);
  prefs.putUChar("volume", settings.volumeLevel);
  prefs.putBool("wifi", settings.wifi);
  prefs.end();
}

size_t loadWifiPassword(char* out, size_t cap) {
  prefs.begin(NAMESPACE, true);
  size_t size = prefs.getString("wifipass", out, cap);  // the length with its NUL, 0 if missing
  prefs.end();
  return size ? strnlen(out, cap) : 0;
}

void saveWifiPassword(const char* password) {
  prefs.begin(NAMESPACE, false);
  prefs.putString("wifipass", password);
  prefs.end();
}

std::optional<PetState> loadPet() {
  uint8_t data[SAVE_SIZE] = {};
  prefs.begin(NAMESPACE, true);
  size_t size = prefs.getBytes("pet", data, sizeof(data));  // 0 for a missing or longer blob
  prefs.end();
  std::optional<PetState> pet = decodeSave(data, size);
  if (pet && size == SAVE_SIZE) std::copy(data, data + SAVE_SIZE, onFlash.begin());
  // An older save loads in today's layout. The boot's save writes it back that way.
  if (pet && size != SAVE_SIZE) Serial.printf("Pet: save v%u read as v%u\n", data[4], PET_VERSION);
  return pet;
}

SaveResult savePet(const PetState& s) {
  SaveBlob blob = encodeSave(s);
  if (blob == onFlash) return SaveResult::Unchanged;
  prefs.begin(NAMESPACE, false);
  bool ok = prefs.putBytes("pet", blob.data(), blob.size()) == blob.size();
  prefs.end();
  if (!ok) return SaveResult::Failed;
  onFlash = blob;
  return SaveResult::Written;
}
