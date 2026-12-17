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
  const std::optional<uint8_t> mode = prefs.isKey("wifimode") ? std::optional(prefs.getUChar("wifimode")) : std::nullopt;
  const std::optional<bool> m8 = prefs.isKey("wifi") ? std::optional(prefs.getBool("wifi")) : std::nullopt;
  prefs.end();
  settings.wifi = savedWifiMode(mode, m8);
  // Guard against bad saved values
  if (settings.brightnessLevel >= NUM_BRIGHTNESS) settings.brightnessLevel = DEFAULT_SETTINGS.brightnessLevel;
  if (settings.volumeLevel >= NUM_VOLUME) settings.volumeLevel = DEFAULT_SETTINGS.volumeLevel;
  if (m8) {  // safe to repeat: a load that stopped halfway finds "wifimode" and removes "wifi"
    prefs.begin(NAMESPACE, false);
    prefs.putUChar("wifimode", static_cast<uint8_t>(settings.wifi));
    prefs.remove("wifi");
    prefs.end();
    Serial.printf("Settings: wifi=%d moved to wifimode=%s\n", *m8, WIFI_MODE_NAMES[static_cast<uint8_t>(settings.wifi)]);
  }
}

void saveSettings() {
  prefs.begin(NAMESPACE, false);
  prefs.putUChar("bright", settings.brightnessLevel);
  prefs.putUChar("volume", settings.volumeLevel);
  prefs.putUChar("wifimode", static_cast<uint8_t>(settings.wifi));
  prefs.end();
}

bool loadHomeSetup(HomeSetup& out) {
  out = {};
  prefs.begin(NAMESPACE, true);
  prefs.getString("homessid", out.ssid, sizeof(out.ssid));  // a missing key leaves the field empty
  prefs.getString("homepass", out.pass, sizeof(out.pass));
  prefs.getString("mqtthost", out.host, sizeof(out.host));
  prefs.getString("mqttuser", out.user, sizeof(out.user));
  prefs.getString("mqttpass", out.key, sizeof(out.key));
  prefs.getString("tz", out.tz, sizeof(out.tz));
  prefs.end();
  return out.ssid[0] != '\0';
}

void saveHomeSetup(const HomeSetup& setup) {
  prefs.begin(NAMESPACE, false);
  prefs.putString("homessid", setup.ssid);
  prefs.putString("homepass", setup.pass);
  prefs.putString("mqtthost", setup.host);
  prefs.putString("mqttuser", setup.user);
  prefs.putString("mqttpass", setup.key);
  prefs.putString("tz", setup.tz);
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
