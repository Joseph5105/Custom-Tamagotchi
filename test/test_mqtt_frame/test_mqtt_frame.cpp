// Frames a broker could send, fed to the vendored PubSubClient through a stub Client.
// The native env builds with AddressSanitizer, so a read or write past the buffer aborts the run.
#include <string>
#include <vector>
#include <unity.h>
#include "../../lib/PubSubClient/src/PubSubClient.cpp"

void setUp() {}
void tearDown() {}

class StubClient : public Client {
 public:
  std::vector<uint8_t> in;
  std::vector<uint8_t> out;
  size_t pos = 0;

  int connect(IPAddress, uint16_t) override { return 1; }
  int connect(const char*, uint16_t) override { return 1; }
  void stop() override {}
  uint8_t connected() override { return 1; }
  int available() override { return in.size() - pos; }
  int read() override { return pos < in.size() ? in[pos++] : -1; }
  int peek() override { return pos < in.size() ? in[pos] : -1; }
  void flush() override {}
  size_t write(uint8_t b) override { out.push_back(b); return 1; }
  size_t write(const uint8_t* b, size_t n) override { out.insert(out.end(), b, b + n); return n; }

  void feed(const std::vector<uint8_t>& bytes) { in.insert(in.end(), bytes.begin(), bytes.end()); }
};

struct Received {
  std::string topic;
  std::string payload;
  bool retained;
};
static std::vector<Received> received;
static bool takes = true;  // what the callback answers: whether it took the message

static bool onMessage(char* topic, uint8_t* payload, unsigned int length, bool retained) {
  TEST_ASSERT_TRUE_MESSAGE(length <= 4096, "the callback got a wrapped payload length");
  received.push_back({topic, std::string(reinterpret_cast<char*>(payload), length), retained});
  return takes;
}

// A PUBLISH. topicLength is what the frame claims, which a broken frame sets apart from topic's size.
static std::vector<uint8_t> publish(uint8_t qos, const std::string& topic, uint16_t topicLength,
                                    const std::string& payload, bool withMessageId = true, bool retain = false) {
  std::vector<uint8_t> rest = {uint8_t(topicLength >> 8), uint8_t(topicLength & 0xFF)};
  rest.insert(rest.end(), topic.begin(), topic.end());
  if (qos == 1 && withMessageId) {
    rest.push_back(0x12);
    rest.push_back(0x34);
  }
  rest.insert(rest.end(), payload.begin(), payload.end());
  std::vector<uint8_t> frame = {uint8_t(MQTTPUBLISH | (qos << 1) | (retain ? 1 : 0))};
  size_t n = rest.size();
  do {
    uint8_t digit = n % 128;
    n /= 128;
    frame.push_back(n > 0 ? digit | 0x80 : digit);
  } while (n > 0);
  frame.insert(frame.end(), rest.begin(), rest.end());
  return frame;
}

static std::vector<uint8_t> publish(uint8_t qos, const std::string& topic, const std::string& payload) {
  return publish(qos, topic, topic.size(), payload);
}

// Connects mqtt through stub with a buffer bufferSize bytes long, with nothing yet received
static void connect(PubSubClient& mqtt, StubClient& stub, uint16_t bufferSize) {
  TEST_ASSERT_TRUE(mqtt.setBufferSize(bufferSize));
  mqtt.setCallback(onMessage);
  stub.feed({MQTTCONNACK, 0x02, 0x00, 0x00});
  TEST_ASSERT_TRUE(mqtt.connect("tama-test"));
  stub.out.clear();
  received.clear();
  takes = true;
}

static const std::vector<uint8_t> PUBACK_1234 = {MQTTPUBACK, 0x02, 0x12, 0x34};

static void test_a_good_qos0_publish_reaches_the_callback() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 512);
  stub.feed(publish(0, "tama/abcdefgh/action", "{\"action\":\"feed\"}"));
  mqtt.loop();
  TEST_ASSERT_EQUAL(1, received.size());
  TEST_ASSERT_EQUAL_STRING("tama/abcdefgh/action", received[0].topic.c_str());
  TEST_ASSERT_EQUAL_STRING("{\"action\":\"feed\"}", received[0].payload.c_str());
}

static void test_a_good_qos1_publish_reaches_the_callback_and_is_acked() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 512);
  stub.feed(publish(1, "tama/abcdefgh/action", "{\"action\":\"feed\"}"));
  mqtt.loop();
  TEST_ASSERT_EQUAL(1, received.size());
  TEST_ASSERT_EQUAL_STRING("{\"action\":\"feed\"}", received[0].payload.c_str());
  TEST_ASSERT_TRUE(stub.out == PUBACK_1234);
}

// A topic that fills the packet exactly is the largest legal one
static void test_a_topic_that_fills_a_full_buffer_still_arrives() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 32);
  stub.feed(publish(0, std::string(28, 't'), ""));
  mqtt.loop();
  TEST_ASSERT_EQUAL(1, received.size());
  TEST_ASSERT_EQUAL(28, received[0].topic.size());
  TEST_ASSERT_EQUAL(0, received[0].payload.size());
}

static void test_a_topic_length_far_past_the_packet_is_dropped() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 512);
  stub.feed(publish(0, "tama/abcdefgh/action", 0xFFFF, "{\"action\":\"feed\"}"));
  mqtt.loop();
  TEST_ASSERT_EQUAL(0, received.size());
}

// The packet fills the 32-byte buffer, and the topic claims one byte more than is left
static void test_a_topic_length_one_past_a_full_buffer_is_dropped() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 32);
  stub.feed(publish(0, std::string(28, 't'), 29, ""));
  mqtt.loop();
  TEST_ASSERT_EQUAL(0, received.size());
}

// QoS 1, and the topic takes the whole packet, so the message id would be read past the buffer
static void test_qos1_with_no_room_for_the_message_id_is_dropped() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 32);
  stub.feed(publish(1, std::string(28, 't'), 28, "", false));
  mqtt.loop();
  TEST_ASSERT_EQUAL(0, received.size());
  TEST_ASSERT_EQUAL(0, stub.out.size());
}

static void test_qos1_with_half_a_message_id_is_dropped() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 32);
  stub.feed(publish(1, std::string(27, 't'), 27, "\x12", false));
  mqtt.loop();
  TEST_ASSERT_EQUAL(0, received.size());
  TEST_ASSERT_EQUAL(0, stub.out.size());
}

static void test_the_retain_flag_reaches_the_callback() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 512);
  stub.feed(publish(1, "tama/abcdefgh/action", 20, "{\"action\":\"feed\"}", true, true));
  stub.feed(publish(1, "tama/abcdefgh/action", "{\"action\":\"play\"}"));
  mqtt.loop();
  mqtt.loop();
  TEST_ASSERT_EQUAL(2, received.size());
  TEST_ASSERT_TRUE(received[0].retained);
  TEST_ASSERT_FALSE(received[1].retained);
}

// The broker keeps a QoS 1 message with no PUBACK, and sends it again
static void test_a_qos1_message_the_callback_refuses_is_not_acked() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 512);
  takes = false;
  stub.feed(publish(1, "tama/abcdefgh/action", "{\"action\":\"feed\"}"));
  mqtt.loop();
  TEST_ASSERT_EQUAL(1, received.size());
  TEST_ASSERT_EQUAL(0, stub.out.size());

  takes = true;
  stub.feed(publish(1, "tama/abcdefgh/action", "{\"action\":\"feed\"}"));
  mqtt.loop();
  TEST_ASSERT_EQUAL(2, received.size());
  TEST_ASSERT_TRUE(stub.out == PUBACK_1234);
}

// Too long for the buffer: dropped, and acked, or the broker would send it at every connect
static void test_an_oversized_qos1_message_is_acked_and_dropped() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 64);
  stub.feed(publish(1, "tama/abcdefgh/msg", std::string(200, 'x')));
  stub.feed(publish(0, "tama/abcdefgh/action", "{\"action\":\"play\"}"));
  mqtt.loop();
  TEST_ASSERT_EQUAL(0, received.size());
  TEST_ASSERT_TRUE(stub.out == PUBACK_1234);
  mqtt.loop();
  TEST_ASSERT_TRUE(mqtt.connected());
  TEST_ASSERT_EQUAL(1, received.size());
  TEST_ASSERT_EQUAL_STRING("{\"action\":\"play\"}", received[0].payload.c_str());
}

static void test_an_oversized_qos0_message_is_dropped_unacked() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 64);
  stub.feed(publish(0, "tama/abcdefgh/msg", std::string(200, 'x')));
  mqtt.loop();
  TEST_ASSERT_EQUAL(0, received.size());
  TEST_ASSERT_EQUAL(0, stub.out.size());
}

// The topic alone overruns the buffer, so the message id never reached it: nothing to ack with
static void test_an_oversized_qos1_message_with_its_id_past_the_buffer_is_dropped() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 32);
  stub.feed(publish(1, std::string(40, 't'), "payload"));
  mqtt.loop();
  TEST_ASSERT_EQUAL(0, received.size());
  TEST_ASSERT_EQUAL(0, stub.out.size());
}

static void test_the_next_good_frame_arrives_after_a_dropped_one() {
  StubClient stub;
  PubSubClient mqtt(stub);
  connect(mqtt, stub, 512);
  stub.feed(publish(0, "tama/abcdefgh/action", 300, "{\"action\":\"feed\"}"));
  stub.feed(publish(0, "tama/abcdefgh/action", "{\"action\":\"play\"}"));
  mqtt.loop();
  mqtt.loop();
  TEST_ASSERT_TRUE(mqtt.connected());
  TEST_ASSERT_EQUAL(1, received.size());
  TEST_ASSERT_EQUAL_STRING("{\"action\":\"play\"}", received[0].payload.c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_good_qos0_publish_reaches_the_callback);
  RUN_TEST(test_a_good_qos1_publish_reaches_the_callback_and_is_acked);
  RUN_TEST(test_a_topic_that_fills_a_full_buffer_still_arrives);
  RUN_TEST(test_a_topic_length_far_past_the_packet_is_dropped);
  RUN_TEST(test_a_topic_length_one_past_a_full_buffer_is_dropped);
  RUN_TEST(test_qos1_with_no_room_for_the_message_id_is_dropped);
  RUN_TEST(test_qos1_with_half_a_message_id_is_dropped);
  RUN_TEST(test_the_retain_flag_reaches_the_callback);
  RUN_TEST(test_a_qos1_message_the_callback_refuses_is_not_acked);
  RUN_TEST(test_an_oversized_qos1_message_is_acked_and_dropped);
  RUN_TEST(test_an_oversized_qos0_message_is_dropped_unacked);
  RUN_TEST(test_an_oversized_qos1_message_with_its_id_past_the_buffer_is_dropped);
  RUN_TEST(test_the_next_good_frame_arrives_after_a_dropped_one);
  return UNITY_END();
}
