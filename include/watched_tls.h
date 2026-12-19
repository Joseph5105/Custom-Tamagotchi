#pragma once
#include <NetworkClientSecure.h>
#include <esp_task_wdt.h>

// The loop watchdog (setup() in main.cpp) restarts the Stick when the loop goes 30 s without a feed.
// Only the loop task is subscribed, so a call from setup(), before the watchdog is on, does nothing.
inline void feedLoopWatchdog() {
  if (esp_task_wdt_status(nullptr) == ESP_OK) esp_task_wdt_reset();
}

#ifdef TAMA_TEST_HOOK
// The test hook's L: the next lookup takes this much longer, as three DNS servers timing out do (7 s each).
inline uint32_t slowLookupMs = 0;
#endif

// A connect blocks in stages, each bounded by its own timeout: the DNS lookup (lwIP gives each
// server 7 s), then the TCP connect and the TLS handshake. Feeding the watchdog between them keeps
// their sum from counting against it (ARCHITECTURE.md section 16). httpsGet()'s HTTPClient and
// linkConnect() both connect through this overload.
class WatchedTls : public NetworkClientSecure {
 public:
  using NetworkClientSecure::connect;
  int connect(const char* host, uint16_t port, int32_t timeoutMs) override {
    feedLoopWatchdog();
    IPAddress ip;
    const bool found = Network.hostByName(host, ip) == 1;
#ifdef TAMA_TEST_HOOK
    if (slowLookupMs) {
      Serial.printf("Slow: test hook L, the lookup takes %lu ms more\n", (unsigned long)slowLookupMs);
      delay(slowLookupMs);
      slowLookupMs = 0;
    }
#endif
    if (!found) return 0;
    feedLoopWatchdog();
    _timeout = timeoutMs;
    const int ok = NetworkClientSecure::connect(ip, port, host, _CA_cert, _cert, _private_key);
    feedLoopWatchdog();
    return ok;
  }
};
