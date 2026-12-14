#pragma once
#include <stdint.h>

// The one melody player (ARCHITECTURE.md section 12). Every sound goes through it, so the volume
// setting is applied in one place, and it never waits for a note to end: soundUpdate() starts
// the next note once the loop comes round after the last one ends.

struct Note {
  uint16_t hz;  // 0 = a rest
  uint16_t ms;  // 0 ends the melody
};

// The jingles, in src/sound.cpp. Each ends with {0, 0}.
namespace jingle {
extern const Note Hatch[], Evolve[], Death[], Care[];
extern const Note Eat[], Play[], Clean[], Sleep[], Medicine[];  // the action bar's actions
}  // namespace jingle

void soundPlay(const Note* melody);        // starts `melody` now, cutting off any that plays
void soundTone(uint16_t hz, uint16_t ms);  // a melody of one note: the screens' clicks and buzzes
void soundUpdate();                        // every loop
void soundVolume(uint8_t volume);          // 0..255, from the volume setting
bool soundPlaying();
