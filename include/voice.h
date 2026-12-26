#pragma once
#include <stddef.h>
#include <stdint.h>

// Plays a voice clip (include/adpcm.h) held in memory or mapped flash, through M5.Speaker: the SPK2
// Hat (ARCHITECTURE.md section 17, Notes from 15a). The loop decodes a few blocks at a time into
// two buffers that take turns, so the clip never has to fit in RAM and the loop goes on as it plays.
// The volume setting applies, as it does to the jingles.

// Starts the clip, cutting off any that plays. False, with a Voice: line, when it isn't a clip or
// there is no memory for its buffers, and then whatever plays goes on. The clip's bytes must stay
// put until it ends.
bool voicePlay(const uint8_t* clip, size_t n);
void voiceUpdate();  // every loop: queues the next blocks, and logs the end
