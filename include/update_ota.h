#pragma once
#include <stdint.h>
#include "web_api.h"

// The Stick's side of an update over the internet (ARCHITECTURE.md section 16). It fetches the
// signed manifest over HTTPS, checks it with update.h, streams the image into the other app slot
// while it hashes it, and reboots into it. The new firmware marks itself valid only once healthy,
// so the bootloader goes back to the old slot after a crash or a reset before that.
// Every URL is fixed config plus the signed version: nothing in a message or the manifest's
// unsigned keys picks where it downloads from.

enum class UpdatePhase : uint8_t { Idle, Check, Avail, Down, Verify, Fail };
constexpr const char* UPDATE_PHASE_NAMES[] = {"idle", "check", "avail", "down", "verify", "fail"};

// setup(), after the pet loads: reads the floor, and notes an update that didn't start.
void updateBoot();
// The firmware is healthy: the pet loaded, the screen drew, and in Online MQTT came up or 90 s
// passed. Marks a new image valid, and raises fwfloor to this version. Once per boot.
void updateHealthy();
bool updateHealthyDone();

// A command from tama/<id>/action. A check waits until the screen dims (its signature check holds
// the loop for about 390 ms, so never during play). An install starts at the next loop.
void updateCommand(const UpdateCommand& c);
bool updateCheckWanted();
bool updateInstallWanted();
// Both block the loop, and drop the MQTT link first, so one TLS session runs at a time.
void updateCheck();
// Shows the Updating screen. Returns only when the install failed: on success the Stick reboots.
void updateInstall();

UpdatePhase updatePhase();
const char* updateProblem();  // why the last check or install failed, "" if none did
Firmware    updateFirmware();

#ifdef TAMA_TEST_HOOK
// The test hook's T: streams the first 1,371,328 bytes of a large file on another github.io site
// through the same pinned roots into the other slot, then throws them away. Prints the time, the
// lowest heap, and the smallest largest-block, for a real Pages download.
void updateTiming();
#endif
