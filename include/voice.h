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
bool voicePlaying();  // from voicePlay() until its Voice: done line
// How loud the clip sounds now: blockLevel() of the block the speaker is at, 0 when none plays. The
// Talk beat moves the kitten's mouth by it (anim.h, talkFace()).
uint16_t voiceLevel();
// The clip playing reads its bytes from [from, to): flash about to be erased there must stop it.
bool voicePlays(const uint8_t* from, const uint8_t* to);
// Decodes no more of the clip playing and cuts the speaker off. Its bytes are never read again, and
// voiceUpdate() logs the end as usual.
void voiceStop();
