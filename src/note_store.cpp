#include <Arduino.h>
#include <esp_partition.h>
#include "clock.h"
#include "messages.h"

// The notes live in the spiffs partition, unused since M8, with no file system on it
// (ARCHITECTURE.md section 17). min_spiffs.csv puts it at 0x3D0000. Any other place means another
// partition table, so the notes stay off rather than write over something.
constexpr uint32_t SPIFFS_AT = 0x3D0000;

class PartitionFlash : public NoteFlash {
 public:
  const esp_partition_t* part = nullptr;
  uint32_t erases = 0;  // sectors erased since boot, so each Msg: line shows what it cost the flash

  bool read(uint32_t at, void* out, size_t n) override {
    return at + n <= NOTES_BYTES && esp_partition_read(part, at, out, n) == ESP_OK;
  }
  bool write(uint32_t at, const void* in, size_t n) override {
    return at + n <= NOTES_BYTES && esp_partition_write(part, at, in, n) == ESP_OK;
  }
  bool erase(uint32_t at, size_t n) override {
    if (at + n > NOTES_BYTES || esp_partition_erase_range(part, at, n) != ESP_OK) return false;
    erases += n / SECTOR;
    return true;
  }
};

static PartitionFlash flash;
static Notes notes(flash);
static bool on = false;

void notesBegin() {
  flash.part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!flash.part || flash.part->address != SPIFFS_AT || flash.part->size < NOTES_BYTES) {
    Serial.println("Notes: off, no spiffs partition at 0x3D0000");
    return;
  }
  const uint32_t t0 = millis();
  notes.load();
  on = true;
  Serial.printf("Notes: %u kept, %u unread, loaded in %lu ms\n", notes.kept(), notes.unread(),
                (unsigned long)(millis() - t0));
}

// The chunk's id comes from the page, a random number, so serial may show it.
Took notesTake(const uint8_t* bytes, size_t n) {
  if (!on) return Took::FlashFailed;
  const uint32_t t0 = millis(), e0 = flash.erases;
  const Took took = notes.take(bytes, n, clockNow(), t0);
  const uint32_t ms = millis() - t0;
  const bool header = n >= CHUNK_HEADER;
  const unsigned index = header ? bytes[2] | bytes[3] << 8 : 0;
  const unsigned long id = header ? bytes[4] | bytes[5] << 8 | bytes[6] << 16 | uint32_t(bytes[7]) << 24 : 0;
  Serial.printf("Msg: %s, chunk %u of %08lx, %u B, %lu ms, %lu erased, notes=%u\n", tookName(took), index, id,
                (unsigned)n, (unsigned long)ms, (unsigned long)(flash.erases - e0), notes.unread());
  return took;
}

uint8_t notesUnread() { return notes.unread(); }

uint32_t notesReadId() { return notes.readId(); }

bool notesAssembling() { return notes.assembling(millis()); }

bool notesReadNewest() {
  const bool marked = on && notes.readNewest();
  Serial.printf("Notes: %s, read=%08lx, notes=%u\n", marked ? "read" : "none to read", (unsigned long)notes.readId(),
                notes.unread());
  return marked;
}
