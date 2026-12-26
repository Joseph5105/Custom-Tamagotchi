#include <Preferences.h>
#include "save_format.h"
#include "settings.h"
#include "storage.h"

static constexpr const char* NAMESPACE = "tama";

static Preferences prefs;
static SaveBlob onFlash{};  // the pet blob flash holds, as far as this boot knows

static void moveM8WifiKey(bool m8Wifi, WifiMode mode) {
  prefs.begin(NAMESPACE, false);
  prefs.putUChar("wifimode", static_cast<uint8_t>(mode));
  prefs.remove("wifi");
  prefs.end();
  Serial.printf("Settings: wifi=%d moved to wifimode=%s\n", m8Wifi, WIFI_MODE_NAMES[static_cast<uint8_t>(mode)]);
}

void loadSettings() {
  prefs.begin(NAMESPACE, true);  // read-only
  settings.brightnessLevel = prefs.getUChar("bright", settings.brightnessLevel);
  settings.volumeLevel     = prefs.getUChar("volume", settings.volumeLevel);
  const std::optional<uint8_t> wifimodeKey = prefs.isKey("wifimode") ? std::optional(prefs.getUChar("wifimode")) : std::nullopt;
  const std::optional<bool> m8WifiKey = prefs.isKey("wifi") ? std::optional(prefs.getBool("wifi")) : std::nullopt;
  prefs.end();
  settings.wifi = savedWifiMode(wifimodeKey, m8WifiKey);
  // Guard against bad saved values
  if (settings.brightnessLevel >= NUM_BRIGHTNESS) settings.brightnessLevel = DEFAULT_SETTINGS.brightnessLevel;
  if (settings.volumeLevel >= NUM_VOLUME) settings.volumeLevel = DEFAULT_SETTINGS.volumeLevel;
  if (m8WifiKey) moveM8WifiKey(*m8WifiKey, settings.wifi);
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
  prefs.getString("homessid", out.ssid, sizeof(out.ssid));
  prefs.getString("homepass", out.pass, sizeof(out.pass));
  prefs.getString("mqtthost", out.brokerHost, sizeof(out.brokerHost));
  prefs.getString("mqttuser", out.brokerUser, sizeof(out.brokerUser));
  prefs.getString("mqttpass", out.brokerPass, sizeof(out.brokerPass));
  prefs.getString("tz", out.tz, sizeof(out.tz));
  prefs.end();
  return out.ssid[0] != '\0';
}

void saveHomeSetup(const HomeSetup& setup) {
  prefs.begin(NAMESPACE, false);
  prefs.putString("homessid", setup.ssid);
  prefs.putString("homepass", setup.pass);
  prefs.putString("mqtthost", setup.brokerHost);
  prefs.putString("mqttuser", setup.brokerUser);
  prefs.putString("mqttpass", setup.brokerPass);
  prefs.putString("tz", setup.tz);
  prefs.end();
}

size_t loadText(const char* key, char* out, size_t cap) {
  prefs.begin(NAMESPACE, true);
  size_t size = prefs.isKey(key) ? prefs.getString(key, out, cap) : 0;  // the length with its NUL
  prefs.end();
  return size ? strnlen(out, cap) : 0;
}

void saveText(const char* key, const char* text) {
  prefs.begin(NAMESPACE, false);
  prefs.putString(key, text);
  prefs.end();
}

uint32_t loadNumber(const char* key) {
  prefs.begin(NAMESPACE, true);
  const uint32_t value = prefs.isKey(key) ? prefs.getULong(key, 0) : 0;
  prefs.end();
  return value;
}

void saveNumber(const char* key, uint32_t value) {
  prefs.begin(NAMESPACE, false);
  if (value) prefs.putULong(key, value);
  else if (prefs.isKey(key)) prefs.remove(key);
  prefs.end();
}

// The longest save petold keeps: 8 times today's. A longer one reads as 0 bytes and is lost.
static constexpr size_t KEEP_MAX = 8 * SAVE_SIZE;

// The bytes of the blob `key` into out, and their count into size, or nullptr for no such key.
// prefs must be open.
static const uint8_t* readBlob(const char* key, uint8_t (&out)[KEEP_MAX], size_t& size) {
  if (!prefs.isKey(key)) {
    size = 0;
    return nullptr;
  }
  size = prefs.getBytes(key, out, sizeof(out));
  return out;
}

std::optional<PetState> loadPet() {
  uint8_t old[KEEP_MAX], cur[KEEP_MAX];
  size_t oldSize, curSize;
  prefs.begin(NAMESPACE, true);
  const uint8_t* const oldAt = readBlob("petold", old, oldSize);
  const uint8_t* const curAt = readBlob("pet", cur, curSize);
  prefs.end();
  if (curSize == SAVE_SIZE) std::copy(cur, cur + SAVE_SIZE, onFlash.begin());
  const SaveChoice c = chooseSave(oldAt, oldSize, curAt, curSize);
  const unsigned curVersion = curSize > 4 ? cur[4] : 0;  // the byte after the magic

  // Kept before the boot's save writes a new egg over it, so a firmware that reads it can bring it back
  if (c.keep) {
    prefs.begin(NAMESPACE, false);
    const bool kept = prefs.putBytes("petold", cur, curSize) == curSize;
    prefs.end();
    Serial.printf("Pet: save unreadable (%u B, v%u), %s\n", (unsigned)curSize, curVersion,
                  kept ? "kept as petold" : "not kept, the write failed");
  } else if (!c.pet && curAt) {
    Serial.printf("Pet: save unreadable (%u B, v%u), not kept: %s\n", (unsigned)curSize, curVersion,
                  oldAt ? "petold holds an older one" : "too long");
  }
  // The pet comes back as "pet" first, then petold goes, so a reset at any point restores it again.
  // A restored pet is not held, whatever egg it replaces.
  if (c.restore) {
    const bool written = savePet(*c.pet) != SaveResult::Failed;
    prefs.begin(NAMESPACE, false);
    if (prefs.isKey(HELD_KEY)) prefs.remove(HELD_KEY);
    if (written) prefs.remove("petold");
    prefs.end();
    Serial.printf("Pet: restored from petold%s\n", written ? "" : ", not written: petold stays");
  } else if (c.pet && curSize != SAVE_SIZE) {
    // An older save loads in today's layout. The boot's save writes it back that way.
    Serial.printf("Pet: save v%u read as v%u\n", curVersion, PET_VERSION);
  }
  return c.pet;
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

#ifdef TAMA_TEST_HOOK
bool testSaveVersion(const char* key, uint8_t version) {
  uint8_t data[SAVE_SIZE];
  prefs.begin(NAMESPACE, false);
  bool ok = prefs.getBytes(key, data, sizeof(data)) == SAVE_SIZE;
  if (ok) {
    data[4] = version;
    const uint16_t crc = crc16(data, SAVE_SIZE - 2);
    data[SAVE_SIZE - 2] = crc;
    data[SAVE_SIZE - 1] = crc >> 8;
    ok = prefs.putBytes(key, data, sizeof(data)) == SAVE_SIZE;
  }
  prefs.end();
  if (ok && strcmp(key, "pet") == 0) std::copy(data, data + SAVE_SIZE, onFlash.begin());
  return ok;
}
#endif
