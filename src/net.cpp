#include <Arduino.h>
#include <Network.h>
#include <NetworkClientSecure.h>
#include <PubSubClient.h>
#include <WebServer.h>
#include <atomic>
#include <esp_event.h>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_random.h>
#include <esp_sntp.h>
#include <esp_wifi.h>
#include "broker_ca.h"
#include "calendar.h"
#include "clock.h"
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

constexpr char NTP_SERVER[] = "pool.ntp.org";
constexpr uint32_t JOIN_TIMEOUT_MS = 20000;

constexpr uint16_t BROKER_PORT = 8883;         // MQTT over TLS
constexpr uint16_t KEEPALIVE_S = 60;           // the broker sends the Last Will 1.5 keepalives after a drop
constexpr uint16_t BROKER_TIMEOUT_S = 3;       // each of the TCP connect, the TLS handshake, and CONNACK
constexpr uint16_t MQTT_BUFFER = 512;          // the longest packet: a state message, with room to spare
constexpr uint32_t STATE_EVERY_MS = 60000;     // the state goes out on each change, and at least this often
constexpr uint32_t QUEUED_GRACE_MS = 1000;     // a check-in waits this long after connecting for queued actions

enum class Radio : uint8_t {
  Off,
  Local,
  NoSetup,
  Joining,
  Joined,
  Waiting,
};

static WebServer server(80);
static Radio radio = Radio::Off;
static esp_netif_t* netif = nullptr;
static ActionQueue queue;
static char name[20] = "";
static char password[PASSWORD_LEN + 1] = "";
static char ip[16] = "none";

static char home[SSID_MAX + 1] = "";
static char tz[TZ_MAX + 1] = "";
static uint8_t failures = 0;
static uint32_t triedAtMs = 0;
static uint32_t retryAtMs = 0;
static const char* problem = "";
static std::atomic<uint8_t> disconnectReason{0};
static std::optional<uint32_t> ntpTime;

// The broker link, while Online is joined. Off: not joined, or no broker saved. Waiting: the next
// connect is due at linkRetryAtMs. Up: connected and subscribed.
enum class Link : uint8_t { Off, Waiting, Up };
constexpr const char* LINK_NAMES[] = {"off", "wait", "up"};
static NetworkClientSecure tls;
static PubSubClient mqtt(tls);
static Link broker = Link::Off;
static bool brokerSaved = false;
static char deviceId[DEVICE_ID_LEN + 1] = "";
static Topics topics = topicsFor("");
static uint8_t linkFailures = 0;
static uint32_t linkRetryAtMs = 0;
static uint32_t upAtMs = 0;
static uint32_t sentAtMs = 0;
static PetState sent{};

static char body[SETUP_BODY_MAX];
static size_t bodySize = 0;
static_assert(SETUP_BODY_MAX >= ACTION_BODY_MAX, "the buffer holds the longest body either route takes");

static Posted post(const char* b, size_t size) {
  const Posted p = postAction(queue, b, size);
  Serial.printf("Web: %d %s\n", p.status, p.action ? actionKey(*p.action) : "-");
  return p;
}

static SetupPosted setup(const char* b, size_t size) {
  const SetupPosted p = postSetup(b, size);
  if (p.status == 200) {
    saveHomeSetup(p.setup);
    Serial.printf("Setup: saved %s, tz %s\n", p.setup.ssid, p.setup.tz);
  } else {
    Serial.printf("Setup: %d %s%s%s\n", p.status, p.field, p.field[0] ? " " : "", p.error);
  }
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

static void postHomeSetup() {
  const SetupPosted p = setup(body, bodySize);
  char json[64];
  if (p.status == 200) {
    snprintf(json, sizeof(json), "{\"saved\":true}");
  } else {
    snprintf(json, sizeof(json), "{\"error\":\"%s\",\"field\":\"%s\"}", p.error, p.field);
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
  {"/api/setup",  HTTP_POST, "POST", postHomeSetup},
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

// Runs in ESP-IDF's event task, so it only hands the reason over. The loop reads it.
static void onDisconnect(void*, esp_event_base_t, int32_t, void* data) {
  disconnectReason = static_cast<wifi_event_sta_disconnected_t*>(data)->reason;
}

static const char* problemName(uint8_t reason) {
  switch (reason) {
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
    case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
      return "not found";
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
      return "bad password";
    default:
      return "failed";
  }
}

// `len` characters the radio's noise picked, and its NUL. ESP-IDF counts esp_random() as only
// pseudo-random while the radio is off, so call it while the radio runs.
static void randomText(char* out, size_t len) {
  for (size_t i = 0; i < len; i++) out[i] = PASSWORD_CHARS[esp_random() % 32];
  out[len] = '\0';
}

// The first time Wi-Fi starts on this Stick, the radio runs a moment as a station, which sends
// nothing, so the hardware random number generator draws on its noise.
static esp_err_t makePassword() {
  esp_err_t err = esp_wifi_set_mode(WIFI_MODE_STA);
  if (!err) err = esp_wifi_start();
  if (err) return err;
  randomText(password, PASSWORD_LEN);
  saveText("wifipass", password);
  return esp_wifi_stop();
}

// Online's radio runs here, so the id is random too. Picked once per Stick and kept in NVS.
static void loadDeviceId() {
  if (deviceId[0]) return;
  if (loadText("mqttid", deviceId, sizeof(deviceId)) != DEVICE_ID_LEN) {
    randomText(deviceId, DEVICE_ID_LEN);
    saveText("mqttid", deviceId);
  }
  topics = topicsFor(deviceId);
}

static int message(const char* topic, const uint8_t* payload, size_t size) {
  const Posted p = mqttAction(queue, topics, topic, payload, size);
  Serial.printf("MQTT: %d %s\n", p.status, p.action ? actionKey(*p.action) : "-");
  return p.status;
}

static void onMessage(char* topic, uint8_t* payload, unsigned int size) { message(topic, payload, size); }

static void publishState() {
  char json[STATE_JSON_MAX];
  const size_t n = stateJson(pet, clockNow(), json, sizeof(json));  // STATE_JSON_MAX fits every pet
  mqtt.publish(topics.state, reinterpret_cast<const uint8_t*>(json), n, true);
  sent = pet;
  sentAtMs = millis();
}

static const char* brokerProblem(int state) {
  switch (state) {
    case MQTT_CONNECTION_TIMEOUT:      return "no answer";
    case MQTT_CONNECTION_LOST:         return "lost";
    case MQTT_CONNECT_BAD_CREDENTIALS:
    case MQTT_CONNECT_UNAUTHORIZED:    return "bad login";
    default:                           return "refused";
  }
}

static void linkRetryLater(const char* what, const char* why) {
  tls.stop();
  if (linkFailures < UINT8_MAX) linkFailures++;
  const uint32_t wait = retryDelayMs(linkFailures);
  linkRetryAtMs = millis() + wait;
  broker = Link::Waiting;
  Serial.printf("MQTT: %s: %s, retry in %lu s\n", what, why, (unsigned long)(wait / 1000));
}

// Blocks the loop for the TLS handshake and CONNACK, each bounded by BROKER_TIMEOUT_S. The broker
// login is read from NVS here and never kept. Serial never shows the broker's host: its name
// holds the cluster's id.
static void linkConnect() {
  HomeSetup saved;
  loadHomeSetup(saved);
  char client[sizeof("tama-") + DEVICE_ID_LEN];
  snprintf(client, sizeof(client), "tama-%s", deviceId);
  const uint32_t startMs = millis();
  Serial.printf("MQTT: connecting as %s\n", client);
  if (!tls.connect(saved.brokerHost, BROKER_PORT, BROKER_TIMEOUT_S * 1000)) {
    char why[80] = "";
    tls.lastError(why, sizeof(why));
    return linkRetryLater("can't connect", why[0] ? why : "no TLS");
  }
  // PubSubClient uses the TLS connection already open. A persistent session (cleanSession false)
  // keeps the subscription and the QoS 1 actions sent while the Stick is away.
  if (!mqtt.connect(client, saved.brokerUser, saved.brokerPass, topics.online, 1, true, "0", false)) {
    return linkRetryLater("can't connect", brokerProblem(mqtt.state()));
  }
  mqtt.subscribe(topics.action, 1);
  mqtt.publish(topics.online, "1", true);
  broker = Link::Up;
  linkFailures = 0;
  upAtMs = millis();
  publishState();
  Serial.printf("MQTT: up as %s in %lu ms, heap %lu\n", client, (unsigned long)(upAtMs - startMs),
                (unsigned long)ESP.getFreeHeap());
}

static void linkUpdate() {
  switch (broker) {
    case Link::Off: break;
    case Link::Waiting:
      if (int32_t(millis() - linkRetryAtMs) >= 0) linkConnect();
      break;
    case Link::Up:
      if (!mqtt.loop()) {  // reads at most one message, and keeps the session alive
        linkFailures = 0;
        linkRetryLater("lost", brokerProblem(mqtt.state()));
      } else if (pet != sent || millis() - sentAtMs >= STATE_EVERY_MS) {
        publishState();
      }
      break;
  }
}

// Leaving Joined. With the Wi-Fi still up, the Stick says it goes offline, retained, so the page
// shows "last seen" at once, and the broker keeps the Last Will. Otherwise the Will says it later.
static void linkOff(bool wifiUp) {
  if (broker == Link::Up && wifiUp) {
    mqtt.publish(topics.online, "0", true);
    mqtt.disconnect();
  }
  tls.stop();
  broker = Link::Off;
}

static void radioOff() {
  if (radio == Radio::Local) server.stop();
  if (radio == Radio::Joined) {
    linkOff(true);
    esp_sntp_stop();
  }
  esp_wifi_stop();
  if (netif) esp_netif_destroy_default_wifi(netif);
  netif = nullptr;
  esp_wifi_deinit();
  strcpy(ip, "none");
  radio = Radio::Off;
}

static esp_err_t driverOn(wifi_mode_t mode) {
  static bool once = false;
  if (!Network.begin()) return ESP_FAIL;
  if (!once) {
    server.addHandler(new Api);
    server.enableDelay(false);  // handleClient() never waits 1 ms when no one is connecting
    tls.setCACert(BROKER_CA);
    tls.setHandshakeTimeout(BROKER_TIMEOUT_S);
    mqtt.setCallback(onMessage);
    mqtt.setBufferSize(MQTT_BUFFER);
    mqtt.setKeepAlive(KEEPALIVE_S);
    mqtt.setSocketTimeout(BROKER_TIMEOUT_S);
    esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, onDisconnect, nullptr, nullptr);
    once = true;
  }
  netif = mode == WIFI_MODE_AP ? esp_netif_create_default_wifi_ap() : esp_netif_create_default_wifi_sta();
  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  esp_err_t err = netif ? esp_wifi_init(&init) : ESP_FAIL;
  if (!err) err = esp_wifi_set_storage(WIFI_STORAGE_RAM);
  if (!err) err = esp_wifi_set_mode(mode);
  return err;
}

static bool failedToStart(esp_err_t err) {
  if (!err) return false;
  Serial.printf("Wi-Fi: failed, %s\n", esp_err_to_name(err));
  radioOff();
  return true;
}

// The access point is configured before the radio starts, so it never beacons as an open network.
static void startLocal() {
  esp_err_t err = driverOn(WIFI_MODE_AP);
  if (!err && loadText("wifipass", password, sizeof(password)) != PASSWORD_LEN) err = makePassword();

  wifi_config_t conf = {};
  memcpy(conf.ap.ssid, netName(), strlen(netName()));
  conf.ap.ssid_len = strlen(netName());
  memcpy(conf.ap.password, password, PASSWORD_LEN);
  conf.ap.authmode = WIFI_AUTH_WPA2_PSK;
  conf.ap.pairwise_cipher = WIFI_CIPHER_TYPE_CCMP;
  conf.ap.channel = 1;
  conf.ap.max_connection = 4;
  conf.ap.beacon_interval = 100;
  if (!err) err = esp_wifi_set_config(WIFI_IF_AP, &conf);
  if (!err) err = esp_wifi_start();
  esp_netif_ip_info_t info;
  if (!err) err = esp_netif_get_ip_info(netif, &info);
  if (failedToStart(err)) return;
  snprintf(ip, sizeof(ip), IPSTR, IP2STR(&info.ip));
  server.begin();
  radio = Radio::Local;
#ifdef TAMA_TEST_HOOK
  Serial.printf("Wi-Fi: local %s %s pass %s\n", netName(), ip, password);  // for web_check.py
#else
  Serial.printf("Wi-Fi: local %s %s\n", netName(), ip);
#endif
}

static void retryLater(const char* why, const char* what) {
  problem = why;
  if (failures < UINT8_MAX) failures++;
  const uint32_t wait = retryDelayMs(failures);
  retryAtMs = millis() + wait;
  radio = Radio::Waiting;
  Serial.printf("Wi-Fi: %s %s: %s, retry in %lu s\n", what, home, why, (unsigned long)(wait / 1000));
}

// esp_wifi_connect() returns at once: the driver scans and joins in its own task.
static void tryJoin() {
  disconnectReason = 0;
  triedAtMs = millis();
  radio = Radio::Joining;
  if (esp_wifi_connect() != ESP_OK) retryLater("failed", "can't join");
}

static void startOnline() {
  HomeSetup saved;
  if (!loadHomeSetup(saved)) {
    home[0] = '\0';
    radio = Radio::NoSetup;
    Serial.println("Wi-Fi: online, not set up");
    return;
  }
  strcpy(home, saved.ssid);
  strcpy(tz, saved.tz);
  brokerSaved = saved.brokerHost[0] != '\0';
  wifi_config_t conf = {};
  memcpy(conf.sta.ssid, saved.ssid, strlen(saved.ssid));
  memcpy(conf.sta.password, saved.pass, strlen(saved.pass));
  esp_err_t err = driverOn(WIFI_MODE_STA);
  if (!err) err = esp_netif_set_hostname(netif, netName());
  if (!err) err = esp_wifi_set_config(WIFI_IF_STA, &conf);
  if (!err) err = esp_wifi_start();
  if (failedToStart(err)) return;
  loadDeviceId();
  failures = 0;
  problem = "";
  Serial.printf("Wi-Fi: online, joining %s\n", home);
  tryJoin();
}

static void joining() {
  wifi_ap_record_t ap;
  esp_netif_ip_info_t info;
  if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK && esp_netif_get_ip_info(netif, &info) == ESP_OK && info.ip.addr) {
    snprintf(ip, sizeof(ip), IPSTR, IP2STR(&info.ip));
    radio = Radio::Joined;
    failures = 0;
    problem = "";
    Serial.printf("Wi-Fi: joined %s as %s in %lu ms\n", home, ip, (unsigned long)(millis() - triedAtMs));
    configTzTime(tz, NTP_SERVER);  // sets TZ, so localtime_r() gives the home's local time
    // The certificate's dates aren't checked (CONFIG_MBEDTLS_HAVE_TIME_DATE is off in this
    // framework), so the broker needs no clock and connects in this same pass.
    broker = brokerSaved ? Link::Waiting : Link::Off;
    linkFailures = 0;
    linkRetryAtMs = millis();
  } else if (const uint8_t reason = disconnectReason.exchange(0)) {
    retryLater(problemName(reason), "can't join");
  } else if (millis() - triedAtMs >= JOIN_TIMEOUT_MS) {
    esp_wifi_disconnect();
    retryLater("no answer", "can't join");
  }
}

static void joined() {
  if (const uint8_t reason = disconnectReason.exchange(0)) {
    linkOff(false);
    esp_sntp_stop();
    strcpy(ip, "none");
    failures = 0;
    retryLater(problemName(reason), "lost");
  } else if (esp_sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {  // reading it resets it
    ntpTime = localEpoch(time(nullptr));
  }
  linkUpdate();
}

void netSet(WifiMode wanted) {
  const RadioPlan plan = wifiPlan(netMode(), wanted);
  if (plan.stop) radioOff();
  switch (plan.start) {
    case WifiMode::Off:    if (plan.stop) Serial.println("Wi-Fi: off"); break;
    case WifiMode::Local:  startLocal(); break;
    case WifiMode::Online: startOnline(); break;
  }
}

void netUpdate() {
  switch (radio) {
    case Radio::Local:   server.handleClient(); break;
    case Radio::Joining: joining(); break;
    case Radio::Joined:  joined(); break;
    case Radio::Waiting:
      if (int32_t(millis() - retryAtMs) >= 0) {
        Serial.printf("Wi-Fi: joining %s, try %u\n", home, failures + 1);
        tryJoin();
      }
      break;
    case Radio::Off:
    case Radio::NoSetup:
      break;
  }
}

std::optional<Action> netNextAction() { return queue.pop(); }

std::optional<uint32_t> netNtpTime() {
  const std::optional<uint32_t> t = ntpTime;
  ntpTime.reset();
  return t;
}

WifiMode netMode() {
  switch (radio) {
    case Radio::Off:   return WifiMode::Off;
    case Radio::Local: return WifiMode::Local;
    default:          return WifiMode::Online;
  }
}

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
  return radio == Radio::Local && esp_wifi_ap_get_sta_list(&list) == ESP_OK ? list.num : 0;
}

const char* netHome() { return home; }

const char* netStatus() {
  static char retry[20];
  switch (radio) {
    case Radio::NoSetup: return "not set up";
    case Radio::Joining: return "joining";
    case Radio::Joined:  return "joined";
    case Radio::Waiting:
      snprintf(retry, sizeof(retry), "retry in %lu s",
               (unsigned long)(std::max(int32_t(retryAtMs - millis()), int32_t(0)) / 1000 + 1));
      return retry;
    default: return "";
  }
}

const char* netProblem() { return problem; }

const char* netLink() { return LINK_NAMES[static_cast<uint8_t>(broker)]; }

bool netCheckingIn() {
  if (radio == Radio::Joining) return true;
  if (radio != Radio::Joined) return false;  // off, not set up, or the join failed
  switch (broker) {
    case Link::Off:     return false;  // no broker saved
    case Link::Waiting: return linkFailures == 0;
    case Link::Up:
      return millis() - upAtMs < QUEUED_GRACE_MS || tls.available() > 0 || !queue.empty() || pet != sent;
  }
  return false;
}

int netPost(const char* b, size_t size) { return post(b, size).status; }

int netPostSetup(const char* b, size_t size) { return setup(b, size).status; }

int netMqttMessage(const char* payload, size_t size) {
  return message(topics.action, reinterpret_cast<const uint8_t*>(payload), size);
}
