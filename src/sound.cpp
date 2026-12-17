#include <M5Unified.h>
#include "sound.h"

namespace jingle {
//                          notes {Hz, ms}                                                   end
const Note Hatch[]    = {{1047, 110}, {1319, 110}, {1568, 110}, {2093, 260},                    {0, 0}};
const Note Evolve[]   = {{784, 100}, {1047, 100}, {1319, 100}, {1568, 200}, {0, 60},
                         {1319, 100}, {1568, 320},                                              {0, 0}};
const Note Care[]     = {{2400, 300},                                                           {0, 0}};
const Note Eat[]      = {{2600, 60}, {0, 40}, {2600, 60}, {0, 40}, {3100, 120},                 {0, 0}};
const Note Play[]     = {{2400, 70}, {3200, 70}, {2400, 70}, {3600, 140},                       {0, 0}};
const Note Clean[]    = {{2300, 100},                                                           {0, 0}};
const Note Sleep[]    = {{800, 100},                                                            {0, 0}};
const Note Medicine[] = {{2000, 100},                                                           {0, 0}};
}  // namespace jingle

static const Note* note = nullptr;  // the note playing now, or nullptr
static uint32_t noteStartMs = 0;
static Note single[2];              // soundTone()'s melody

static void start(const Note* n) {
  if (n->ms == 0) {
    note = nullptr;
    return;
  }
  note = n;
  noteStartMs = millis();
  if (n->hz) {
    M5.Speaker.tone(n->hz, n->ms);  // queued to the speaker's own task: returns at once
  } else {
    M5.Speaker.stop();
  }
}

void soundPlay(const Note* melody) { start(melody); }

void soundTone(uint16_t hz, uint16_t ms) {
  single[0] = {hz, ms};
  single[1] = {0, 0};
  start(single);
}

void soundUpdate() {
  if (note && millis() - noteStartMs >= note->ms) start(note + 1);
}

// The test build is silent: the speaker stays at 0 while the setting, [state] vol= and NVS keep
// the user's level. soundPlaying() follows the melody, not the speaker, so it reads the same.
#ifdef TAMA_TEST_HOOK
void soundVolume(uint8_t) { M5.Speaker.setVolume(0); }
#else
void soundVolume(uint8_t volume) { M5.Speaker.setVolume(volume); }
#endif

bool soundPlaying() { return note != nullptr; }
