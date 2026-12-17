// M13a spike: can the buzzer speak? Throwaway. Build: pio run -e m5stick-c-voicespike
// Button A plays the variant at full volume, button B moves to the next one.
// Serial 'p' plays it muted and 'n' moves on, so a script can time playback without sound.
#include <M5Unified.h>

#define CLIP(sym)                                                     \
  extern const uint8_t _binary_spike_clips_##sym##_raw_start[];       \
  extern const uint8_t _binary_spike_clips_##sym##_raw_end[];
CLIP(v8k) CLIP(v11k) CLIP(v16k) CLIP(v8k_loud) CLIP(v11k_loud)
#define DATA(sym) _binary_spike_clips_##sym##_raw_start, _binary_spike_clips_##sym##_raw_end

enum Kind : uint8_t { CLIP, JINGLE, CLIPPED };

struct Variant {
  const char* name;
  Kind kind;
  const uint8_t* start;
  const uint8_t* end;
  uint32_t clipHz;
  uint32_t outHz;  // speaker_config_t::sample_rate: the delta-sigma bit rate is 32x this
  uint8_t mag;     // speaker_config_t::magnification: the board default is 48
};

// The Feed jingle from src/sound.cpp, played with tone() as the pet does: the loudness to compare.
struct Tone { uint16_t hz, ms; };
const Tone EAT[] = {{2600, 60}, {0, 40}, {2600, 60}, {0, 40}, {3100, 120}};

const Variant VARIANTS[] = {
    {"Feed jingle", JINGLE, nullptr, nullptr, 0, 48000, 48},
    {"11k clipped", CLIPPED, DATA(v11k_loud), 11025, 48000, 48},
    {"8k clipped", CLIPPED, DATA(v8k_loud), 8000, 48000, 48},
    {"8k plain", CLIP, DATA(v8k), 8000, 48000, 48},
    {"11k plain", CLIP, DATA(v11k), 11025, 48000, 48},
    {"16k plain", CLIP, DATA(v16k), 16000, 48000, 48},
    {"8k loud", CLIP, DATA(v8k_loud), 8000, 48000, 48},
    {"11k loud", CLIP, DATA(v11k_loud), 11025, 48000, 48},
    {"11k loud mag96", CLIP, DATA(v11k_loud), 11025, 48000, 96},
    {"11k loud out96k", CLIP, DATA(v11k_loud), 11025, 96000, 48},
    {"8k loud mag96", CLIP, DATA(v8k_loud), 8000, 48000, 96},
};

// "Clipped" speech: every sample is pushed to fully on or fully off, so the buzzer swings as hard as
// it does for a jingle. Harsh, but the words often survive.
uint8_t* clipped[2] = {nullptr, nullptr};  // for VARIANTS[1] and [2]
void makeClipped() {
  for (int i = 0; i < 2; ++i) {
    const Variant& v = VARIANTS[1 + i];
    const size_t len = v.end - v.start;
    clipped[i] = (uint8_t*)malloc(len);
    for (size_t k = 0; k < len; ++k) {
      const int d = int(v.start[k]) - 128;
      clipped[i][k] = d > 6 ? 255 : d < -6 ? 0 : 128;  // a small dead band keeps hiss out of the gaps
    }
  }
}
constexpr size_t COUNT = sizeof(VARIANTS) / sizeof(VARIANTS[0]);

size_t current = 0;

void applyConfig(const Variant& v) {
  M5.Speaker.end();
  auto cfg = M5.Speaker.config();
  cfg.sample_rate = v.outHz;
  cfg.magnification = v.mag;
  M5.Speaker.config(cfg);
  M5.Speaker.begin();
}

void draw(const char* status) {
  const Variant& v = VARIANTS[current];
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setCursor(4, 4);
  M5.Display.print("Voice test");
  M5.Display.setCursor(4, 30);
  M5.Display.printf("%u/%u %s", unsigned(current + 1), unsigned(COUNT), v.name);
  M5.Display.setTextSize(1);
  M5.Display.setCursor(4, 70);
  M5.Display.printf("clip %lu Hz, out %lu Hz, mag %u", (unsigned long)v.clipHz, (unsigned long)v.outHz, v.mag);
  M5.Display.setCursor(4, 84);
  M5.Display.print(status);
  M5.Display.setCursor(4, 110);
  M5.Display.print("A: play    B: next variant");
}

void playJingle(bool muted) {
  draw("playing...");
  M5.Speaker.setVolume(muted ? 0 : 255);
  const uint32_t t0 = millis();
  for (const Tone& t : EAT) {
    if (t.hz) M5.Speaker.tone(t.hz, t.ms);
    delay(t.ms);
  }
  Serial.printf("[play] 1 \"Feed jingle\" muted=%d took_ms=%lu\n", muted, (unsigned long)(millis() - t0));
  draw("played the Feed jingle");
}

void play(bool muted) {
  const Variant& v = VARIANTS[current];
  if (v.kind == JINGLE) return playJingle(muted);
  const size_t len = v.end - v.start;
  const uint8_t* data = v.kind == CLIPPED ? clipped[current - 1] : v.start;
  const uint32_t expectMs = uint32_t(uint64_t(len) * 1000 / v.clipHz);
  draw("playing...");
  M5.Speaker.setVolume(muted ? 0 : 255);
  const uint32_t t0 = millis();
  const bool queued = M5.Speaker.playRaw(data, len, v.clipHz, false, 1, 0, true);
  uint32_t loops = 0, maxGap = 0, last = t0;
  while (queued && M5.Speaker.isPlaying()) {
    M5.update();
    const uint32_t now = millis();
    maxGap = max(maxGap, now - last);
    last = now;
    ++loops;
    delay(1);
  }
  const uint32_t tookMs = millis() - t0;
  Serial.printf("[play] %u \"%s\" muted=%d queued=%d bytes=%u clipHz=%lu outHz=%lu mag=%u expect_ms=%lu took_ms=%lu loops=%lu max_gap_ms=%lu\n",
                unsigned(current + 1), v.name, muted, queued, unsigned(len), (unsigned long)v.clipHz,
                (unsigned long)v.outHz, v.mag, (unsigned long)expectMs, (unsigned long)tookMs, (unsigned long)loops,
                (unsigned long)maxGap);
  char status[48];
  snprintf(status, sizeof(status), "played %lu ms (clip %lu ms)", (unsigned long)tookMs, (unsigned long)expectMs);
  draw(status);
}

void next() {
  current = (current + 1) % COUNT;
  applyConfig(VARIANTS[current]);
  Serial.printf("[variant] %u \"%s\"\n", unsigned(current + 1), VARIANTS[current].name);
  draw("ready");
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  Serial.begin(115200);
  M5.Display.setRotation(1);
  makeClipped();
  applyConfig(VARIANTS[current]);
  Serial.printf("[voicespike] ready, %u variants\n", unsigned(COUNT));
  draw("ready");
}

void loop() {
  M5.update();
  if (M5.BtnA.wasPressed()) play(false);
  if (M5.BtnB.wasPressed()) next();
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == 'p') play(true);
    if (c == 'n') next();
  }
  delay(5);
}
