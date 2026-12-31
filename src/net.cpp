#include <Arduino.h>
#include <Network.h>
#include <PubSubClient.h>
#include <atomic>
#include <esp_event.h>
#include <esp_heap_caps.h>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_random.h>
#include <esp_sntp.h>
#include <esp_wifi.h>
#include <lwip/sockets.h>
#include "broker_ca.h"
#include "calendar.h"
#include "clock.h"
#include "messages.h"
#include "net.h"
#include "screen.h"
#include "storage.h"
#include "update_ota.h"
#include "watched_tls.h"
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
// The Wi-Fi driver's heap, sized for a pet's few small requests, not ESP-IDF's throughput defaults.
// Frames held at once, each way, about 1.7 KB each: the default 32 let a burst from any joined
// device take 47 KB in a moment, under the 60 KB floor. 8 holds a 4 s UDP flood to about 17 KB, and
// a GET still answers through it. Receive buffers kept for the radio from start to stop: the
// default 8 cost 9 KB more than 4, which left Online's TLS handshake at 60.3 to 61.4 KB.
constexpr int WIFI_FRAME_BUFFERS = 8;
constexpr int WIFI_RX_BUFFERS = 4;

constexpr uint16_t BROKER_PORT = 8883;         // MQTT over TLS
constexpr uint16_t KEEPALIVE_S = 60;           // EMQX sends the Last Will 90 to 120 s after the last packet
constexpr uint16_t BROKER_TIMEOUT_S = 3;       // each of the TCP connect, the TLS handshake, and CONNACK
// The longest packet: a note's or a voice's chunk on tama/<id>/msg is 1,060 B with its MQTT header and topic.
// PubSubClient reads a longer one through and drops it, acked if QoS 1 so the broker never sends it again.
constexpr uint16_t MQTT_BUFFER = 1100;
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

static NetworkServer server(80);
static Radio radio = Radio::Off;
static esp_netif_t* netif = nullptr;
static ActionQueue queue;
static SetupPrompt prompt;
static char name[20] = "";
static char password[PASSWORD_LEN + 1] = "";
static char ip[16] = "none";

static char home[SSID_MAX + 1] = "";
static char tz[TZ_MAX + 1] = "";
static uint8_t failures = 0;
static uint32_t triedAtMs = 0;
static uint32_t retryAtMs = 0;
static NetProblem problem = NetProblem::None;
static std::atomic<uint8_t> disconnectReason{0};
static std::optional<uint32_t> ntpTime;

// The broker link, while Online is joined. Off: not joined, or no broker saved. Waiting: the next
// connect is due at linkRetryAtMs. Up: connected and subscribed.
enum class Link : uint8_t { Off, Waiting, Up };
constexpr const char* LINK_NAMES[] = {"off", "wait", "up"};
static WatchedTls tls;  // feeds the loop watchdog between the lookup, the connect and the handshake
static PubSubClient mqtt(tls);
static Link broker = Link::Off;
static bool brokerSaved = false;
static bool linkHeld = false;  // an update at boot joins without the broker (netJoinForUpdate)
static char deviceId[DEVICE_ID_LEN + 1] = "";
static Topics topics = topicsFor("");
static uint8_t linkFailures = 0;
static uint32_t linkRetryAtMs = 0;
static uint32_t upAtMs = 0;
static uint32_t sentAtMs = 0;
static PetState sent{};
static Firmware sentFw{};
static std::optional<UpdateCommand> command;
static Inbox sentInbox{};

// One web connection at a time. Each loop moves it on without waiting: it reads what has arrived,
// or writes what the socket takes. REQUEST_MS after it opened, it closes, done or not, so no client
// can hold the loop or the server.
enum class Conn : uint8_t { Idle, Reading, Writing };
static NetworkClient client;
static Conn conn = Conn::Idle;
static uint32_t openedMs = 0;
static char request[HEAD_MAX + SETUP_BODY_MAX];  // the longest head, then the longest body
static_assert(ACTION_BODY_MAX <= SETUP_BODY_MAX, "a setup is the longest body any route takes");
static size_t got = 0;      // bytes of `request` read
static size_t bodyAt = 0;   // where the body starts, 0 until the head's blank line has arrived
static RequestHead head{};
static Reply reply{};
static char replyHeadText[REPLY_HEAD_MAX];
struct Chunk {
  const char* at;
  size_t left;
};
static Chunk out[2];  // the reply's head, then its body

static void logReply(Path path, const Reply& r) {
  if (r.status != 200) Serial.printf("%s: %d %s\n", path == Path::Setup ? "Setup" : "Web", r.status, r.note);
}

static Reply serve(const RequestHead& h, const char* body, size_t size) {
  Stick stick{queue, prompt, pet, millis()};
  const Reply r = answer(h, body, size, stick);
  logReply(h.path, r);
  return r;
}

static void closeConn() {
  client.stop();
  conn = Conn::Idle;
}

static void startReply(const Reply& r) {
  reply = r;
  Chunk body{reply.json, strlen(reply.json)};
  if (reply.body == Body::Page) body = {INDEX_HTML, size_t(INDEX_HTML_END - INDEX_HTML)};
  if (reply.body == Body::Script) body = {APP_JS, size_t(APP_JS_END - APP_JS)};
  out[0] = {replyHeadText, replyHead(reply, body.left, replyHeadText, sizeof(replyHeadText))};
  out[1] = body;
  conn = Conn::Writing;
}

static void refuse(Path path, const Reply& r) {
  logReply(path, r);
  startReply(r);
}

// Reads what has arrived, without waiting. Once the head is in, the checks run. A refused request
// gets its reply at once and never has its body read: a Content-Length over the route's limit
// closes the connection after the 413.
static void readRequest() {
  const size_t want = bodyAt ? bodyAt + head.length : sizeof(request);
  const int n = recv(client.fd(), request + got, want - got, MSG_DONTWAIT);
  if (n > 0) got += n;
  if (!bodyAt) {
    const char* blank = static_cast<const char*>(memmem(request, std::min(got, HEAD_MAX), "\r\n\r\n", 4));
    if (!blank && got >= HEAD_MAX) return refuse(Path::Unknown, refusal(431, "head too long"));
    if (blank) {
      const std::optional<RequestHead> parsed = parseHead(request, blank - request);
      if (!parsed) return refuse(Path::Unknown, refusal(400, "not http"));
      head = *parsed;
      if (const std::optional<Reply> refused = checkHead(head)) return refuse(head.path, *refused);
      bodyAt = blank + 4 - request;
      if (head.method != Method::Post) head.length = 0;
    }
  }
  if (bodyAt && got >= bodyAt + head.length) return startReply(serve(head, request + bodyAt, head.length));
  if (n == 0 || (n < 0 && errno != EWOULDBLOCK && errno != EAGAIN)) closeConn();  // gone before it finished
}

// Writes what the socket takes now. The reply's last byte closes the connection.
static void writeReply() {
  for (Chunk& c : out) {
    if (!c.left) continue;
    const int n = send(client.fd(), c.at, c.left, MSG_DONTWAIT);
    if (n < 0 && errno != EWOULDBLOCK && errno != EAGAIN) return closeConn();
    if (n > 0) {
      c.at += n;
      c.left -= n;
    }
    if (c.left) return;  // the socket is full: the rest goes next loop
  }
  closeConn();
}

static void webUpdate() {
  if (conn == Conn::Idle) {
    client = server.accept();
    if (!client) return;
    conn = Conn::Reading;
    openedMs = millis();
    got = bodyAt = 0;
  }
  if (millis() - openedMs >= REQUEST_MS) {
    Serial.printf("Web: closed after %lu ms, %s\n", (unsigned long)REQUEST_MS,
                  conn == Conn::Reading ? "still reading" : "still writing");
    return closeConn();
  }
  if (conn == Conn::Reading) readRequest();
  if (conn == Conn::Writing) writeReply();
}

// Runs in ESP-IDF's event task, so it only hands the reason over. The loop reads it.
static void onDisconnect(void*, esp_event_base_t, int32_t, void* data) {
  disconnectReason = static_cast<wifi_event_sta_disconnected_t*>(data)->reason;
}

static NetProblem problemOf(uint8_t reason) {
  switch (reason) {
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
    case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
      return NetProblem::NotFound;
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
      return NetProblem::BadPassword;
    default:
      return NetProblem::Failed;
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

// The phone's notes and voices so far, for the state.
static Inbox inbox() { return {notesUnread(), notesReadId(), voicesKept(), voicesHeard()}; }

static int message(const char* topic, const uint8_t* payload, size_t size) {
  if (strcmp(topic, topics.msg) == 0) {
    const bool voice = size > 0 && payload[0] == static_cast<uint8_t>(MsgKind::Voice);
    return (voice ? voicesTake(payload, size) : notesTake(payload, size)) == Took::FlashFailed ? 500 : 202;
  }
  const Posted p = mqttAction(queue, topics, topic, payload, size);
  if (p.command) {
    command = p.command;
    Serial.printf("MQTT: %d %s %lu%s\n", p.status, p.command->kind == UpdateCommand::Install ? "install" : "check",
                  (unsigned long)p.command->version, p.command->retry ? " retry" : "");
    return p.status;
  }
  Serial.printf("MQTT: %d %s\n", p.status, p.action ? actionKey(*p.action) : "-");
  return p.status;
}

// Returns whether the broker may forget the message: PubSubClient acks a QoS 1 one only then. A
// retained one is dropped and acked: it is old, and the broker would hand it over at every subscribe.
// An action refused for a full queue (503) isn't acked, so the broker sends it again.
static bool onMessage(char* topic, uint8_t* payload, unsigned int size, bool retained) {
  if (retained) {
    Serial.printf("MQTT: retained, dropped\n");
    return true;
  }
  return message(topic, payload, size) != 503;
}

static void publishState() {
  char json[STATE_JSON_MAX];
  const Firmware fw = updateFirmware();
  const Inbox in = inbox();
  const size_t n = stateJson(pet, fw, clockNow(), in, json, sizeof(json));  // STATE_JSON_MAX fits
  if (!mqtt.publish(topics.state, reinterpret_cast<const uint8_t*>(json), n, true)) return;  // tried again next loop
  sentInbox = in;
  sent = pet;
  sentFw = fw;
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
#ifdef TAMA_OTA_NO_MQTT
  return linkRetryLater("can't connect", "test image without MQTT");  // ota_check.py's image
#endif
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
  feedLoopWatchdog();  // the CONNECT write and the CONNACK wait, up to BROKER_TIMEOUT_S each
  if (!mqtt.subscribe(topics.action, 1) || !mqtt.subscribe(topics.msg, 1)) {
    return linkRetryLater("can't subscribe", "write failed");
  }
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
      } else if (pet != sent || updateFirmware() != sentFw || inbox() != sentInbox ||
                 millis() - sentAtMs >= STATE_EVERY_MS) {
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
  if (radio == Radio::Local) {
    closeConn();
    server.end();
  }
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
  init.dynamic_rx_buf_num = WIFI_FRAME_BUFFERS;
  init.dynamic_tx_buf_num = WIFI_FRAME_BUFFERS;
  init.static_rx_buf_num = WIFI_RX_BUFFERS;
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
  if (!err && loadText("wifipass", password, sizeof(password)) != PASSWORD_LEN) {
    err = makePassword();
    if (!err) err = esp_wifi_set_mode(WIFI_MODE_AP);  // makePassword left the radio a station
  }

  wifi_config_t conf = {};
  memcpy(conf.ap.ssid, netName(), strlen(netName()));
  conf.ap.ssid_len = strlen(netName());
  memcpy(conf.ap.password, password, PASSWORD_LEN);
  // WPA2/WPA3 transition (ARCHITECTURE.md section 15, row 5): a phone that speaks WPA3 joins with SAE,
  // which gives it keys nobody else can derive from the password, and protected management frames,
  // which stop a forged deauth. A WPA2-only device still joins with the same password.
  conf.ap.authmode = WIFI_AUTH_WPA2_WPA3_PSK;
  conf.ap.pairwise_cipher = WIFI_CIPHER_TYPE_CCMP;
  conf.ap.pmf_cfg.capable = true;
  conf.ap.pmf_cfg.required = false;
  conf.ap.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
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

static void retryLater(NetProblem why, const char* what) {
  problem = why;
  if (failures < UINT8_MAX) failures++;
  const uint32_t wait = retryDelayMs(failures);
  retryAtMs = millis() + wait;
  radio = Radio::Waiting;
  Serial.printf("Wi-Fi: %s %s: %s, retry in %lu s\n", what, home, NET_PROBLEM_NAMES[static_cast<uint8_t>(why)],
                (unsigned long)(wait / 1000));
}

#ifdef TAMA_TEST_HOOK
// The test hook's J: the next join fails as an association the router refused does. RTC memory
// keeps it through the restart into the install, and the magic tells it from a power-on's noise.
constexpr uint32_t FAIL_NEXT_JOIN = 0x4a4f494e;
static RTC_NOINIT_ATTR uint32_t failNextJoin;
void netFailNextJoin() { failNextJoin = FAIL_NEXT_JOIN; }
#endif

// esp_wifi_connect() returns at once: the driver scans and joins in its own task.
static void tryJoin() {
  disconnectReason = 0;
  triedAtMs = millis();
  radio = Radio::Joining;
#ifdef TAMA_TEST_HOOK
  if (failNextJoin == FAIL_NEXT_JOIN) {
    failNextJoin = 0;
    disconnectReason = WIFI_REASON_ASSOC_FAIL;  // joining() takes it as the driver's
    return;
  }
#endif
  if (esp_wifi_connect() != ESP_OK) retryLater(NetProblem::Failed, "can't join");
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
  problem = NetProblem::None;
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
    problem = NetProblem::None;
    Serial.printf("Wi-Fi: joined %s as %s in %lu ms\n", home, ip, (unsigned long)(millis() - triedAtMs));
    configTzTime(tz, NTP_SERVER);  // sets TZ, so localtime_r() gives the home's local time
    // The certificate's dates aren't checked (CONFIG_MBEDTLS_HAVE_TIME_DATE is off in this
    // framework), so the broker needs no clock and connects in this same pass.
    broker = brokerSaved && !linkHeld ? Link::Waiting : Link::Off;
    linkFailures = 0;
    linkRetryAtMs = millis();
  } else if (const uint8_t reason = disconnectReason.exchange(0)) {
    retryLater(problemOf(reason), "can't join");
  } else if (millis() - triedAtMs >= JOIN_TIMEOUT_MS) {
    esp_wifi_disconnect();
    retryLater(NetProblem::NoAnswer, "can't join");
  }
}

static void joined() {
  if (const uint8_t reason = disconnectReason.exchange(0)) {
    linkOff(false);
    esp_sntp_stop();
    strcpy(ip, "none");
    failures = 0;
    retryLater(problemOf(reason), "lost");
  } else if (esp_sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {  // reading it resets it
    ntpTime = localEpoch(time(nullptr));
  }
  linkUpdate();
}

// heap_min in [state] counts from the last mode change, so a Local after Online isn't charged with
// Online's TLS handshake. The line keeps each mode's lowest, for the checks that hold it to the floor.
static void heapWindow(WifiMode leaving) {
  Serial.printf("Heap: %s lowest %lu\n", WIFI_MODE_NAMES[static_cast<uint8_t>(leaving)],
                (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
  heap_caps_monitor_local_minimum_free_size_stop();  // fails harmlessly the first time
  heap_caps_monitor_local_minimum_free_size_start();
}

void netSet(WifiMode wanted) {
  const RadioPlan plan = wifiPlan(netMode(), wanted);
  const WifiMode leaving = netMode();
  if (plan.stop) radioOff();  // the mode's teardown counts as its own
  if (plan.stop || plan.start != WifiMode::Off) heapWindow(leaving);
  switch (plan.start) {
    case WifiMode::Off:    if (plan.stop) Serial.println("Wi-Fi: off"); break;
    case WifiMode::Local:  startLocal(); break;
    case WifiMode::Online: startOnline(); break;
  }
}

void netUpdate() {
  if (prompt.expire(millis())) Serial.println("Setup: not saved, no answer in 60 s");
  switch (radio) {
    case Radio::Local:   webUpdate(); break;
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

std::optional<UpdateCommand> netNextCommand() {
  const std::optional<UpdateCommand> c = command;
  command.reset();
  return c;
}

void netPauseLink(bool sayOffline) {
  if (radio != Radio::Joined || broker == Link::Off) return;
  if (broker == Link::Up) {
    if (sayOffline) mqtt.publish(topics.online, "0", true);
    mqtt.disconnect();  // a clean disconnect: the broker keeps the Last Will
  }
  tls.stop();
  broker = Link::Waiting;
  linkRetryAtMs = millis();
}

bool netJoined() { return radio == Radio::Joined; }

bool netJoinForUpdate(uint32_t timeoutMs) {
  linkHeld = true;
  netSet(WifiMode::Online);
  const uint32_t startMs = millis();
  // A failed try waits for its retry, 15 s later, so one refused association doesn't end the join.
  while ((radio == Radio::Joining || radio == Radio::Waiting) && millis() - startMs < timeoutMs) {
    feedLoopWatchdog();
    netUpdate();
    delay(10);
  }
  return radio == Radio::Joined;
}

void netReleaseLink() {
  linkHeld = false;
  if (radio == Radio::Joined && brokerSaved && broker == Link::Off) {
    broker = Link::Waiting;
    linkRetryAtMs = millis();
  }
}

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

// The radio runs, so esp_random() draws on its noise. The access point starts again with the new
// password, so every phone must join again.
const char* netNewPassword() {
  if (radio != Radio::Local) return nullptr;
  randomText(password, PASSWORD_LEN);
  saveText("wifipass", password);
  Serial.println("Wi-Fi: new password");
  radioOff();
  startLocal();
  return password;
}

const char* netIp() { return ip; }

int netStations() {
  wifi_sta_list_t list;
  return radio == Radio::Local && esp_wifi_ap_get_sta_list(&list) == ESP_OK ? list.num : 0;
}

const char* netHome() { return home; }

NetStatus netStatus() {
  switch (radio) {
    case Radio::NoSetup: return NetStatus::NotSetUp;
    case Radio::Joining: return NetStatus::Joining;
    case Radio::Joined:  return NetStatus::Joined;
    case Radio::Waiting: return NetStatus::Retry;
    default:             return NetStatus::None;
  }
}

uint32_t netRetryS() { return std::max(int32_t(retryAtMs - millis()), int32_t(0)) / 1000 + 1; }

const char* netStatusText() {
  static constexpr const char* NAMES[] = {"", "not set up", "joining", "joined"};
  static char retry[20];
  const NetStatus s = netStatus();
  if (s != NetStatus::Retry) return NAMES[static_cast<uint8_t>(s)];
  snprintf(retry, sizeof(retry), "retry in %lu s", (unsigned long)netRetryS());
  return retry;
}

NetProblem netProblem() { return problem; }

const char* netLink() { return LINK_NAMES[static_cast<uint8_t>(broker)]; }

bool netCheckingIn() {
  if (radio == Radio::Joining) return true;
  if (radio != Radio::Joined) return false;  // off, not set up, or the join failed
  switch (broker) {
    case Link::Off:     return false;  // no broker saved
    case Link::Waiting: return linkFailures == 0;
    case Link::Up:
      return millis() - upAtMs < QUEUED_GRACE_MS || tls.available() > 0 || !queue.empty() || pet != sent ||
             notesAssembling() || voicesAssembling();
  }
  return false;
}

// The test hook's posts skip the HTTP checks, which test/test_web covers, and take the same path
// from there.
int netPost(const char* b, size_t size) {
  return serve({Method::Post, Path::Action, true, Origin::None, true, false, long(size)}, b, size).status;
}

int netPostSetup(const char* b, size_t size) {
  return serve({Method::Post, Path::Setup, true, Origin::None, false, true, long(size)}, b, size).status;
}

bool netSetupWaiting() { return prompt.waiting(); }

uint32_t netSetupLeftMs() { return prompt.leftMs(millis()); }

void netSetupShow() { prompt.show(); }

bool netSetupShown() { return prompt.shown(); }

void netSetupAnswer(bool save) {
  const std::optional<HomeSetup> setup = prompt.answer(save);
  if (!setup) {
    Serial.println("Setup: not saved, B");
    return;
  }
  saveHomeSetup(*setup);
  Serial.printf("Setup: saved %s, tz %s\n", setup->ssid, setup->tz);
}

int netMqttMessage(const char* payload, size_t size) {
  return message(topics.action, reinterpret_cast<const uint8_t*>(payload), size);
}

int netMsg(const uint8_t* payload, size_t size) { return message(topics.msg, payload, size); }
