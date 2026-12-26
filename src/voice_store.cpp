#include <Arduino.h>
#include <esp_partition.h>
#include "clock.h"
#include "messages.h"
#include "voice.h"

// The voice lives in the spiffs partition's second 64 KB (ARCHITECTURE.md section 17), the first
// being the notes'. min_spiffs.csv puts the partition at 0x3D0000. Any other place means another
// partition table, so the voice stays off rather than write over something.
constexpr uint32_t SPIFFS_AT = 0x3D0000;

// The region through NoteFlash: offsets from its first byte, each access held inside it. The kept
// clip plays straight from the region mapped into memory, so an erase under the clip playing
// stops it first: the speaker never plays flash that is being rewritten.
class VoiceFlash : public NoteFlash {
 public:
  const esp_partition_t* part = nullptr;
  const uint8_t* mapped = nullptr;  // the region, mapped for the whole run
  uint32_t erases = 0;              // sectors erased since boot, for each Msg: line

  bool read(uint32_t at, void* out, size_t n) override {
    return at + n <= VOICE_BYTES && esp_partition_read(part, NOTES_BYTES + at, out, n) == ESP_OK;
  }
  bool write(uint32_t at, const void* in, size_t n) override {
    return at + n <= VOICE_BYTES && esp_partition_write(part, NOTES_BYTES + at, in, n) == ESP_OK;
  }
  bool erase(uint32_t at, size_t n) override {
    if (at + n > VOICE_BYTES) return false;
    if (voicePlays(mapped + at, mapped + at + n)) voiceStop();
    if (esp_partition_erase_range(part, NOTES_BYTES + at, n) != ESP_OK) return false;
    erases += n / SECTOR;
    return true;
  }
};

static VoiceFlash flash;
static Voices voices(flash);
static bool on = false;

void voicesBegin() {
  flash.part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!flash.part || flash.part->address != SPIFFS_AT || flash.part->size < NOTES_BYTES + VOICE_BYTES) {
    Serial.println("Voice: off, no spiffs partition at 0x3D0000");
    return;
  }
  // One 64 KB page of the data cache's address space, kept for the whole run. Writes and erases
  // through esp_partition_* keep the mapping's cache up to date.
  const void* mapped = nullptr;
  esp_partition_mmap_handle_t handle;
  if (esp_partition_mmap(flash.part, NOTES_BYTES, VOICE_BYTES, ESP_PARTITION_MMAP_DATA, &mapped, &handle) != ESP_OK) {
    Serial.println("Voice: off, the region can't be mapped");
    return;
  }
  flash.mapped = static_cast<const uint8_t*>(mapped);
  const uint32_t t0 = millis();
  voices.load();
  on = true;
  const std::optional<Voices::Where> kept = voices.kept();
  if (kept) {
    Serial.printf("Voice: kept %08lx, %s, %lu B, loaded in %lu ms\n", (unsigned long)voices.keptId(),
                  voices.heardId() ? "heard" : "unheard", (unsigned long)kept->length, (unsigned long)(millis() - t0));
  } else {
    Serial.printf("Voice: none kept, loaded in %lu ms\n", (unsigned long)(millis() - t0));
  }
}

// The chunk's id comes from the page, a random number, so serial may show it.
Took voicesTake(const uint8_t* bytes, size_t n) {
  if (!on) return Took::FlashFailed;
  const uint32_t t0 = millis(), e0 = flash.erases;
  const Took took = voices.take(bytes, n, clockNow(), t0);
  const uint32_t ms = millis() - t0;
  const bool header = n >= CHUNK_HEADER;
  const unsigned index = header ? bytes[2] | bytes[3] << 8 : 0;
  const unsigned long id = header ? bytes[4] | bytes[5] << 8 | bytes[6] << 16 | uint32_t(bytes[7]) << 24 : 0;
  Serial.printf("Msg: %s, voice chunk %u of %08lx, %u B, %lu ms, %lu erased, voice=%08lx\n", tookName(took), index, id,
                (unsigned)n, (unsigned long)ms, (unsigned long)(flash.erases - e0), (unsigned long)voices.keptId());
  return took;
}

uint32_t voicesKept() { return voices.keptId(); }

uint32_t voicesHeard() { return voices.heardId(); }

bool voicesWaiting() { return voices.keptId() != 0 && voices.heardId() == 0; }

bool voicesAssembling() { return voices.assembling(millis()); }

bool voicesFlowing() { return voices.flowing(millis()); }

bool voicesListen() {
  const std::optional<Voices::Where> kept = on ? voices.kept() : std::nullopt;
  if (!kept) {
    Serial.println("Voice: none to listen");
    return false;
  }
  // The bytes the speaker will read, through the mapping, checked against the CRC the take checked
  // through esp_partition_read(): a stale cache or a worn sector shows here, not as noise.
  const uint8_t* clip = flash.mapped + kept->at;
  const uint32_t crc = crc32(clip, kept->length);
  uint8_t header[SLOT_HEADER];
  if (!flash.read(kept->at - SLOT_HEADER, header, sizeof header) ||
      crc != (header[12] | header[13] << 8 | header[14] << 16 | uint32_t(header[15]) << 24)) {
    Serial.printf("Voice: kept %08lx reads wrong through the mapping\n", (unsigned long)voices.keptId());
    return false;
  }
  if (!voicePlay(clip, kept->length)) return false;
  const bool heard = voices.markHeard();
  Serial.printf("Voice: listen %08lx, heard=%08lx%s\n", (unsigned long)voices.keptId(), (unsigned long)voices.heardId(),
                heard ? "" : ", the heard mark failed");
  return true;
}
