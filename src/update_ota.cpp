#include <M5Unified.h>
#include <HTTPClient.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <esp_rom_sys.h>
#include <esp_timer.h>
#include <psa/crypto.h>
#include <memory>
#include "messages.h"
#include "net.h"
#include "pages_ca.h"
#include "power.h"
#include "screen.h"
#include "settings.h"
#include "storage.h"
#include "update.h"
#include "update_key.h"
#include "update_ota.h"
#include "watched_tls.h"

// Where updates come from. The normal build has one source, GitHub Pages, pinned to its roots and
// checked against the key in update_key.h. The test build can be pointed at the Mac's HTTPS rig
// (ota_check.py), with the rig's own CA and a throwaway key, and only the test build.
struct Source {
  const char* host;
  uint16_t port;
  const char* dir;  // manifest.json and tama-<version>.bin sit here
  const char* ca;
  const uint8_t* key;
};
#if (defined(TAMA_OTA_CRASH) || defined(TAMA_OTA_NO_MQTT) || defined(TAMA_OTA_HANG)) && !defined(TAMA_TEST_HOOK)
#error "the broken images are ota_check.py's, for the test build only"
#endif
#ifdef TAMA_OTA_RIG
#ifndef TAMA_TEST_HOOK
#error "the rig's CA and key are for the test build only"
#endif
#include "ota_rig.h"  // made by ota_check.py: RIG_HOST, RIG_PORT, RIG_CA, RIG_KEY
static const Source SOURCE = {RIG_HOST, RIG_PORT, "/fw/", RIG_CA, RIG_KEY};
#else
static const Source SOURCE = {"joseph5105.github.io", 443, "/Custom-Tamagotchi/fw/", PAGES_CA, UPDATE_PUBLIC_KEY};
#endif

// A new image that hasn't marked itself valid this long after it started goes back to the old one.
// It marks itself a minute after MQTT comes up, so MQTT has nine minutes. They hold a router's
// restart: the joins and connects, 15 s apart and doubling, try five times in them. The rig's
// test images alone may shorten it.
#ifdef TAMA_OTA_DEADLINE_S
#ifndef TAMA_TEST_HOOK
#error "a shorter deadline is for the rig's test images only"
#endif
constexpr uint32_t DEADLINE_S = TAMA_OTA_DEADLINE_S;
#else
constexpr uint32_t DEADLINE_S = 600;
#endif
constexpr uint32_t CHECK_EVERY_MS = 60000;  // a check at most this often, whoever asks
constexpr uint32_t JOIN_MS = 25000;         // an install's join to the home Wi-Fi, at boot
constexpr uint32_t CONNECT_MS = 5000;       // the TCP connect, and the TLS handshake
constexpr uint32_t STALL_MS = 10000;        // no byte for this long ends a download
constexpr uint32_t DOWNLOAD_MS = 120000;    // nor may a whole download take longer
constexpr int BATTERY_MIN = 50;             // percent, unless on USB power
constexpr int PROGRESS_STEP = 5;            // the Updating screen redraws every 5 %

static UpdatePhase phase = UpdatePhase::Idle;
static const char* problem = "";
static bool checkWanted = false;
static uint32_t installWanted = 0;  // the version to install, 0 for none
static bool installRetry = false;   // its command said "retry": it may be the version that failed
static_assert(UPDATE_INSTALL_HOLD_MS == NOTE_IDLE_MS, "an install waits as long as a message may idle");
static uint32_t installWantedMs = 0;  // when its command came
static bool installHeld = false;      // the hold for a message coming in is logged
static uint32_t lastCheckMs = 0;
static bool checkedOnce = false;
static uint32_t available = 0;      // a newer signed version the last check found
static uint32_t failed = 0;         // "fwfail": installed, but didn't start
static uint32_t floorVersion = 0;   // "fwfloor": the highest version this Stick has run
static bool pendingVerify = false;  // this boot runs a new image the bootloader will roll back
static esp_timer_handle_t deadline = nullptr;  // rolls a pending image back, see DEADLINE_S
static HealthClock healthClock;
static bool healthy = false;
static bool installedOnce = false;  // this boot ran an install, which failed
static uint32_t lastInstallMs = 0;

// What the last download measured
struct Measured {
  uint32_t ms, connectHeapMin, heapMin, blockMin;  // connectHeapMin: the TLS handshake and the reply's head
};
static Measured measured{};

static void fail(const char* why) {
  phase = UpdatePhase::Fail;
  problem = why;
  Serial.printf("Update: failed, %s\n", why);
}

static bool online() {
  if (netJoined()) return true;
  fail("offline");
  return false;
}

static const char* httpProblem(int code) {
  static char text[16];
  if (code < 0) return "no answer";
  snprintf(text, sizeof(text), "http %d", code);
  return text;
}

// One HTTPS GET of host:port/path through the pinned roots `ca`. Hands each piece of the body to
// take(data, size, offset) and stops after `cap` bytes. A Content-Length other than `length`
// refuses it unread (-1 skips that). Returns the bytes taken, or -1 with the reason given.
// The lowest heap and largest block during it go to `measured`. Its buffer comes from the heap for
// the download only, since Online with MQTT up has no room to spare.
template <typename Take>
static int32_t httpsGet(const char* host, uint16_t port, const char* ca, const char* path, uint32_t cap,
                        int32_t length, Take take) {
  constexpr size_t BUF = 2048;
  heap_caps_monitor_local_minimum_free_size_stop();
  heap_caps_monitor_local_minimum_free_size_start();
  const uint32_t startMs = millis();
  uint32_t blockMin = ESP.getMaxAllocHeap();
  WatchedTls tls;  // feeds the loop watchdog between the lookup, the connect and the reply
  tls.setCACert(ca);
  tls.setHandshakeTimeout(CONNECT_MS / 1000);
  HTTPClient http;
  http.setReuse(false);
  http.useHTTP10(true);  // no chunked body: the Content-Length, or the connection's end
  http.setConnectTimeout(CONNECT_MS);
  http.setTimeout(STALL_MS);
  int32_t got = -1;
  const int code = http.begin(tls, host, port, path, true) ? http.GET() : -1;
  const uint32_t connectHeapMin = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
  heap_caps_monitor_local_minimum_free_size_stop();
  heap_caps_monitor_local_minimum_free_size_start();
  // The buffer comes after the handshake, the heap's lowest point
  std::unique_ptr<uint8_t[]> buf(code == 200 ? new (std::nothrow) uint8_t[BUF] : nullptr);
  if (code == 200 && !buf) {
    fail("no memory");
  } else if (code != 200) {
    fail(httpProblem(code));
  } else if (length >= 0 && http.getSize() >= 0 && http.getSize() != length) {
    fail(updateCheckName(UpdateCheck::SizeMismatch));
  } else {
    NetworkClient* stream = http.getStreamPtr();
    got = 0;
    uint32_t lastMs = millis();
    while (uint32_t(got) < cap) {
      feedLoopWatchdog();  // a check runs in the loop
      const int ready = stream->available();
      if (ready > 0) {
        const int n = stream->read(buf.get(), std::min<size_t>({size_t(ready), BUF, size_t(cap - got)}));
        if (n > 0) {
          blockMin = std::min<uint32_t>(blockMin, ESP.getMaxAllocHeap());
          if (!take(buf.get(), size_t(n), uint32_t(got))) {
            got = -1;
            break;
          }
          got += n;
          lastMs = millis();
          continue;
        }
      }
      if (!stream->connected()) break;  // the server closed: the whole body, or less
      if (millis() - lastMs >= STALL_MS || millis() - startMs >= DOWNLOAD_MS) {
        Serial.printf("Update: stalled at %ld B\n", (long)got);
        break;
      }
      delay(2);
    }
  }
  http.end();
  measured = {millis() - startMs, connectHeapMin, (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
              blockMin};
  return got;
}

// Fetches manifest.json and checks it: the signature against SOURCE.key, then a version above the
// running one and the floor. `m` holds only what the signature covers.
static bool fetchManifest(Manifest& m) {
  constexpr size_t TEXT = UPDATE_MANIFEST_MAX + 1;  // a byte more than the limit shows one too long
  std::unique_ptr<char[]> text(new (std::nothrow) char[TEXT]);
  if (!text) {
    fail("no memory");
    return false;
  }
  char* const into = text.get();
  char path[48];
  snprintf(path, sizeof(path), "%smanifest.json", SOURCE.dir);
  const int32_t n = httpsGet(SOURCE.host, SOURCE.port, SOURCE.ca, path, TEXT, -1,
                             [into](const uint8_t* data, size_t size, uint32_t at) {
                               memcpy(into + at, data, size);
                               return true;
                             });
  if (n < 0) return false;
  const uint32_t startMs = millis();
  const UpdateCheck c = updateVerifyManifest(into, size_t(n), SOURCE.key, FW_VERSION, floorVersion, m);
  Serial.printf("Update: manifest %ld B, %s, verify %lu ms\n", (long)n, updateCheckName(c),
                (unsigned long)(millis() - startMs));
  if (c != UpdateCheck::Ok) fail(updateCheckName(c));
  return c == UpdateCheck::Ok;
}

// The timer task runs it, so a loop that hangs can't hold it off. The ROM's printf takes no lock
// the hung loop might hold.
static void deadlinePassed(void*) {
  esp_rom_printf("Update: no MQTT in %u s, back to the old firmware\n", (unsigned)DEADLINE_S);
  esp_ota_mark_app_invalid_rollback_and_reboot();
  esp_restart();  // no valid slot to go back to: the bootloader decides
}

// Arduino's initArduino() calls this before setup(), and marks a pending image valid unless it
// returns true, which would make every new image valid before it ran a line of ours.
// updateWatch() marks it. The deadline starts here, so a hang anywhere in setup() counts.
extern "C" bool verifyRollbackLater() {
  esp_ota_img_states_t state;
  pendingVerify = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
                  state == ESP_OTA_IMG_PENDING_VERIFY;
  if (pendingVerify) {
    const esp_timer_create_args_t args = {.callback = deadlinePassed, .name = "fw deadline"};
    if (esp_timer_create(&args, &deadline) != ESP_OK ||
        esp_timer_start_once(deadline, uint64_t(DEADLINE_S) * 1000000) != ESP_OK) {
      deadline = nullptr;
    }
  }
  return true;
}

void updateBoot() {
  floorVersion = loadNumber("fwfloor");
  failed = loadNumber("fwfail");
  const uint32_t tried = loadNumber("fwtry");
  // The install wrote fwtry, then pointed the bootloader at the new slot. Running something else
  // now, with the bootloader holding an invalid slot, means it rolled back.
  if (tried && tried != FW_VERSION && esp_ota_get_last_invalid_partition()) {
    failed = tried;
    saveNumber("fwfail", failed);
    saveNumber("fwtry", 0);
    Serial.printf("Update: %lu didn't start, back on %u\n", (unsigned long)failed, FW_VERSION);
  }
  Serial.printf("Update: slot %s%s, floor %lu, from %s\n", esp_ota_get_running_partition()->label,
                pendingVerify ? " pending verify" : "", (unsigned long)floorVersion, SOURCE.host);
  if (pendingVerify) {
    Serial.printf("Update: back to the old firmware in %lu s unless MQTT comes up\n",
                  deadline ? (unsigned long)DEADLINE_S : 0UL);
  }
}

void updateWatch(bool mqttUp) {
  if (healthy || !healthClock.healthy(mqttUp, millis())) return;
  healthy = true;
  // The deadline stops first. If it already fired, its rollback is under way and wins, so this
  // image must not raise the floor or clear fwtry: the old one would refuse it, or never learn it failed.
  if (pendingVerify) {
    if (deadline && esp_timer_stop(deadline) != ESP_OK) return;
    deadline = nullptr;  // stopped: a retry doesn't stop it again
    if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) {
      healthy = false;  // try again next loop
      return;
    }
    pendingVerify = false;
    Serial.printf("Update: %u marked valid\n", FW_VERSION);
  }
  if (loadNumber("fwtry") == FW_VERSION) {
    saveNumber("fwtry", 0);
    failed = 0;
    saveNumber("fwfail", 0);
  }
  if (FW_VERSION > floorVersion) {  // only ever upward
    floorVersion = FW_VERSION;
#ifdef TAMA_TEST_HOOK
    // A test image's version isn't a release, and a floor it left would refuse the real one.
    Serial.printf("Update: floor %lu, not saved by a test build\n", (unsigned long)floorVersion);
#else
    saveNumber("fwfloor", floorVersion);
    Serial.printf("Update: floor %lu\n", (unsigned long)floorVersion);
#endif
  }
}

bool updatePendingVerify() { return pendingVerify; }

void updateCommand(const UpdateCommand& c) {
  if (c.kind == UpdateCommand::Install) {
    installWanted = c.version;
    installRetry = c.retry;
    installWantedMs = millis();
    installHeld = false;
  } else if (checkedOnce && millis() - lastCheckMs < CHECK_EVERY_MS) {
    Serial.println("Update: check skipped, one ran under a minute ago");
  } else {
    checkWanted = true;
  }
}

bool updateCheckWanted() { return checkWanted; }

bool updateInstallWanted() { return installWanted != 0; }

bool updateInstallReady(bool arriving) {
  if (!installWanted) return false;
  if (!updateInstallHolds(arriving, millis() - installWantedMs)) return true;
  if (!installHeld) Serial.println("Update: install waits for a message coming in");
  installHeld = true;
  return false;
}

void updateCheck() {
  checkWanted = false;
  checkedOnce = true;
  lastCheckMs = millis();
  problem = "";
  if (!online()) return;
  phase = UpdatePhase::Check;
  netPauseLink(false);
  Manifest m;
  available = fetchManifest(m) ? m.version : 0;
  Serial.printf("Update: checked in %lu ms, heap_min %lu connecting, block %lu\n", (unsigned long)measured.ms,
                (unsigned long)measured.connectHeapMin, (unsigned long)measured.blockMin);
  if (available) {
    phase = UpdatePhase::Avail;
    Serial.printf("Update: available %lu\n", (unsigned long)available);
  }
}

void updateInstall() {
  const uint32_t want = installWanted;
  installWanted = 0;
  problem = "";
  const uint32_t sinceMs = installedOnce ? millis() - lastInstallMs : UINT32_MAX;
  if (const char* why = updateInstallRefusal(want, available, failed, sinceMs, pendingVerify, installRetry)) {
    return fail(why);
  }
  if (!online()) return;
  if (!powerOnUsb() && M5.Power.getBatteryLevel() < BATTERY_MIN) return fail("battery low");
  saveNumber("fwget", want);
  Serial.printf("Update: installing %lu after a restart%s\n", (unsigned long)want,
                want == failed ? ", again after it didn't start" : "");
  updateScreenDraw(Str::UpdRestarting, -1);
  netPauseLink(true);
  Serial.flush();
  esp_restart();
}

// At boot, before the canvas: the download's TLS handshake has the canvas's 64.8 KB to spare.
// Returns only if it failed.
static void install(uint32_t want) {
  Serial.printf("Update: installing %lu\n", (unsigned long)want);
  phase = UpdatePhase::Check;
  updateScreenDraw(Str::UpdChecking, -1);
  if (settings.wifi != WifiMode::Online || !netJoinForUpdate(JOIN_MS)) return fail("offline");
  Manifest m;
  if (!fetchManifest(m)) return;
  if (m.version != want) return fail("manifest changed");
  const esp_partition_t* slot = esp_ota_get_next_update_partition(nullptr);
  if (!slot || m.size > slot->size) return fail("no slot");
  esp_ota_handle_t ota;
  if (esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) return fail("flash");
  psa_hash_operation_t hash = PSA_HASH_OPERATION_INIT;
  if (psa_crypto_init() != PSA_SUCCESS || psa_hash_setup(&hash, PSA_ALG_SHA_256) != PSA_SUCCESS) {
    esp_ota_abort(ota);
    return fail("hash");
  }

  phase = UpdatePhase::Down;
  updateScreenDraw(Str::UpdUpdating, 0);
  char path[48];
  snprintf(path, sizeof(path), "%stama-%lu.bin", SOURCE.dir, (unsigned long)m.version);
  int shown = 0;
  const int32_t got = httpsGet(SOURCE.host, SOURCE.port, SOURCE.ca, path, m.size, int32_t(m.size),
                               [&](const uint8_t* data, size_t size, uint32_t at) {
                                 if (esp_ota_write(ota, data, size) != ESP_OK) {
                                   fail("flash");
                                   return false;
                                 }
                                 psa_hash_update(&hash, data, size);
                                 const int percent = int(uint64_t(at + size) * 100 / m.size);
                                 if (percent >= shown + PROGRESS_STEP) {
                                   shown = percent - percent % PROGRESS_STEP;
                                   updateScreenDraw(Str::UpdUpdating, shown);
                                 }
                                 return true;
                               });
  uint8_t digest[32] = {};
  size_t digestLen = 0;
  psa_hash_finish(&hash, digest, sizeof(digest), &digestLen);
  if (got < 0) {
    esp_ota_abort(ota);
    return;
  }
  Serial.printf("Update: downloaded %ld of %lu B in %lu ms, heap_min %lu connecting, %lu downloading, block %lu\n",
                (long)got, (unsigned long)m.size, (unsigned long)measured.ms, (unsigned long)measured.connectHeapMin,
                (unsigned long)measured.heapMin, (unsigned long)measured.blockMin);

  phase = UpdatePhase::Verify;
  const UpdateCheck c = updateCheckImage(m, uint32_t(got), digest);
  if (c != UpdateCheck::Ok) {
    esp_ota_abort(ota);
    return fail(updateCheckName(c));
  }
  if (esp_ota_end(ota) != ESP_OK) return fail("not an app image");  // ends the handle either way
  // fwtry first: if the power goes now, the old slot still boots, and the rollback check at the
  // next boot also needs an invalid slot before it reports a failure.
  saveNumber("fwtry", m.version);
  if (esp_ota_set_boot_partition(slot) != ESP_OK) {
    saveNumber("fwtry", 0);
    return fail("flash");
  }
  updateScreenDraw(Str::UpdRestarting, 100);
  Serial.printf("Update: %lu in %s, restarting\n", (unsigned long)m.version, slot->label);
  Serial.flush();
  delay(300);
  esp_restart();
}

#ifdef TAMA_TEST_HOOK
static void timing();
#endif

void updateBootInstall() {
#ifdef TAMA_TEST_HOOK
  if (loadNumber("fwtime")) {
    saveNumber("fwtime", 0);
    timing();
    return netReleaseLink();
  }
#endif
  const uint32_t want = loadNumber("fwget");
  if (!want) return;
  saveNumber("fwget", 0);  // once: a crash or a reset during it boots as usual
  install(want);
  installedOnce = true;  // the next may start a minute after this one failed
  lastInstallMs = millis();
  netReleaseLink();
}

UpdatePhase updatePhase() { return phase; }

const char* updateProblem() { return problem; }

Firmware updateFirmware() { return {FW_VERSION, available, failed}; }

#ifdef TAMA_TEST_HOOK
void updateTimingAtBoot() {
  saveNumber("fwtime", 1);
  netPauseLink(true);
  Serial.flush();
  esp_restart();
}

// The same start as install(): at boot, before the canvas, with the broker held off.
static void timing() {
  constexpr uint32_t BYTES = 1371328;  // the size section 16 gives for an image
  if (settings.wifi != WifiMode::Online || !netJoinForUpdate(JOIN_MS)) return fail("offline");
  const esp_partition_t* slot = esp_ota_get_next_update_partition(nullptr);
  esp_ota_handle_t ota;
  if (!slot || esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) return fail("flash");
  psa_hash_operation_t hash = PSA_HASH_OPERATION_INIT;
  psa_crypto_init();
  psa_hash_setup(&hash, PSA_ALG_SHA_256);
  // esp_ota_write() wants an app image's first byte, so the first piece starts with one. The
  // rest goes to flash as it came.
  const int32_t got = httpsGet("mozilla.github.io", 443, PAGES_CA, "/pdf.js/build/pdf.worker.mjs", BYTES, -1,
                               [&](const uint8_t* data, size_t size, uint32_t at) {
                                 if (at == 0) const_cast<uint8_t*>(data)[0] = 0xE9;
                                 psa_hash_update(&hash, data, size);
                                 return esp_ota_write(ota, data, size) == ESP_OK;
                               });
  uint8_t digest[32];
  size_t digestLen;
  psa_hash_finish(&hash, digest, sizeof(digest), &digestLen);
  esp_ota_abort(ota);
  Serial.printf("Update: timing %ld of %lu B from mozilla.github.io in %lu ms, heap_min %lu connecting, %lu downloading,"
                " block %lu\n", (long)got, (unsigned long)BYTES, (unsigned long)measured.ms,
                (unsigned long)measured.connectHeapMin, (unsigned long)measured.heapMin, (unsigned long)measured.blockMin);
}
#endif
