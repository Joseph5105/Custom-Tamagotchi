#include <Arduino.h>
#include <Network.h>
#include <WebServer.h>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include "net.h"
#include "screen.h"
#include "storage.h"
#include "web_api.h"

// The page, built into the firmware from data/ (board_build.embed_files in platformio.ini)
extern const char INDEX_HTML[] asm("_binary_data_index_html_start");
extern const char INDEX_HTML_END[] asm("_binary_data_index_html_end");
extern const char APP_JS[] asm("_binary_data_app_js_start");
extern const char APP_JS_END[] asm("_binary_data_app_js_end");

constexpr size_t PASSWORD_LEN = 10;
constexpr char PASSWORD_CHARS[] = "abcdefghijkmnpqrstuvwxyz23456789";  // no l, o, 0 or 1 to misread
static_assert(sizeof(PASSWORD_CHARS) - 1 == 32, "32 characters: 5 random bits each, no bias");

static WebServer server(80);
static esp_netif_t* ap = nullptr;  // the access point's network interface, while the radio is on
static bool serving = false;       // the radio is on and the server answers
static ActionQueue queue;
static char name[20] = "";
static char password[PASSWORD_LEN + 1] = "";
static char ip[16] = "none";

// The POST body being read: its first ACTION_BODY_MAX bytes and its whole size
static char body[ACTION_BODY_MAX];
static size_t bodySize = 0;

static Posted post(const char* b, size_t size) {
  const Posted p = postAction(queue, b, size);
  Serial.printf("Web: %d %s\n", p.status, p.action ? actionKey(*p.action) : "-");
  return p;
}

static void sendJson(int status, const char* json) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(status, "application/json", json);
}

static void getPage() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML, INDEX_HTML_END - INDEX_HTML);
}

static void getScript() {
  server.send_P(200, "text/javascript; charset=utf-8", APP_JS, APP_JS_END - APP_JS);
}

static void getPet() {
  char json[PET_JSON_MAX];
  petJson(pet, json, sizeof(json));  // PET_JSON_MAX fits every pet (test/test_web)
  sendJson(200, json);
}

static void postPetAction() {
  const Posted p = post(body, bodySize);
  char json[40];
  if (p.status == 202) {
    snprintf(json, sizeof(json), "{\"queued\":\"%s\"}", actionKey(*p.action));
  } else {
    snprintf(json, sizeof(json), "{\"error\":\"%s\"}",
             p.status == 413 ? "too long" : p.status == 503 ? "busy" : "unknown action");
  }
  sendJson(p.status, json);
}

struct Route {
  const char* path;
  HTTPMethod method;
  const char* allow;  // the Allow header of a 405
  void (*serve)();
};

static const Route ROUTES[] = {
  {"/",           HTTP_GET,  "GET",  getPage},
  {"/app.js",     HTTP_GET,  "GET",  getScript},
  {"/api/pet",    HTTP_GET,  "GET",  getPet},
  {"/api/action", HTTP_POST, "POST", postPetAction},
};

// Every request comes here. The server reads a body in chunks into raw(), which keeps only its
// first bytes, so no request can make the server hold a long body in the heap.
class Api : public RequestHandler {
  bool canHandle(WebServer&, HTTPMethod, const String&) override { return true; }
  bool canRaw(WebServer&, const String&) override { return true; }

  void raw(WebServer&, const String&, HTTPRaw& r) override {
    if (r.status == RAW_START) {
      bodySize = 0;
    } else if (r.status == RAW_WRITE) {
      if (bodySize < sizeof(body)) memcpy(body + bodySize, r.buf, std::min(r.currentSize, sizeof(body) - bodySize));
      bodySize += r.currentSize;
    }
  }

  bool handle(WebServer& s, HTTPMethod method, const String& uri) override {
    for (const Route& route : ROUTES) {
      if (uri != route.path) continue;
      if (method == route.method) {
        route.serve();
      } else {
        Serial.printf("Web: 405 %s\n", uri.c_str());
        s.sendHeader("Allow", route.allow);
        sendJson(405, "{\"error\":\"method not allowed\"}");
      }
      bodySize = 0;
      return true;
    }
    Serial.printf("Web: 404 %s\n", uri.c_str());
    sendJson(404, "{\"error\":\"not found\"}");
    bodySize = 0;
    return true;
  }
};

// The first time Wi-Fi starts on this Stick, the radio runs a moment as a station, which sends
// nothing, so the hardware random number generator draws on its noise. ESP-IDF counts
// esp_random() as only pseudo-random while the radio is off.
static esp_err_t makePassword() {
  esp_err_t err = esp_wifi_set_mode(WIFI_MODE_STA);
  if (!err) err = esp_wifi_start();
  if (err) return err;
  for (size_t i = 0; i < PASSWORD_LEN; i++) password[i] = PASSWORD_CHARS[esp_random() % 32];
  password[PASSWORD_LEN] = '\0';
  saveWifiPassword(password);
  return esp_wifi_stop();
}

static void radioOff() {
  if (serving) server.stop();
  serving = false;
  esp_wifi_stop();
  if (ap) esp_netif_destroy_default_wifi(ap);
  ap = nullptr;
  esp_wifi_deinit();
  strcpy(ip, "none");
}

// The access point is configured before the radio starts, so it never beacons as an open network.
static bool radioOn() {
  static bool routed = false;
  if (!routed) {
    server.addHandler(new Api);
    server.enableDelay(false);  // handleClient() never waits 1 ms when no one is connecting
    routed = true;
  }
  if (!Network.begin()) return false;
  ap = esp_netif_create_default_wifi_ap();
  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  esp_err_t err = ap ? esp_wifi_init(&init) : ESP_FAIL;
  if (!err) err = esp_wifi_set_storage(WIFI_STORAGE_RAM);  // the driver keeps nothing in flash
  if (!err && loadWifiPassword(password, sizeof(password)) != PASSWORD_LEN) err = makePassword();

  wifi_config_t conf = {};
  memcpy(conf.ap.ssid, netName(), strlen(netName()));
  conf.ap.ssid_len = strlen(netName());
  memcpy(conf.ap.password, password, PASSWORD_LEN);
  conf.ap.authmode = WIFI_AUTH_WPA2_PSK;
  conf.ap.pairwise_cipher = WIFI_CIPHER_TYPE_CCMP;
  conf.ap.channel = 1;
  conf.ap.max_connection = 4;
  conf.ap.beacon_interval = 100;
  if (!err) err = esp_wifi_set_mode(WIFI_MODE_AP);
  if (!err) err = esp_wifi_set_config(WIFI_IF_AP, &conf);
  if (!err) err = esp_wifi_start();
  esp_netif_ip_info_t info;
  if (!err) err = esp_netif_get_ip_info(ap, &info);
  if (err) {
    Serial.printf("Wi-Fi: failed, %s\n", esp_err_to_name(err));
    radioOff();
    return false;
  }
  snprintf(ip, sizeof(ip), IPSTR, IP2STR(&info.ip));
  server.begin();
  serving = true;
  return true;
}

bool netSet(bool on) {
  if (on == serving) return serving;
  if (!on) {
    radioOff();
    Serial.println("Wi-Fi: off");
  } else if (radioOn()) {
#ifdef TAMA_TEST_HOOK
    Serial.printf("Wi-Fi: on %s %s pass %s\n", netName(), ip, password);  // for web_check.py
#else
    Serial.printf("Wi-Fi: on %s %s\n", netName(), ip);
#endif
  }
  return serving;
}

void netUpdate() {
  if (serving) server.handleClient();
}

std::optional<Action> netNextAction() { return queue.pop(); }

bool netOn() { return serving; }

const char* netName() {
  if (!name[0]) {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);  // the BSSID phones see ends in the same 4 digits
    snprintf(name, sizeof(name), "Tamagotchi-%02X%02X", mac[4], mac[5]);
  }
  return name;
}

const char* netPassword() { return password; }

const char* netIp() { return ip; }

int netStations() {
  wifi_sta_list_t list;
  return serving && esp_wifi_ap_get_sta_list(&list) == ESP_OK ? list.num : 0;
}

int netPost(const char* b, size_t size) { return post(b, size).status; }
