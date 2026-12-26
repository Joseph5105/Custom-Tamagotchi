#pragma once
#include <stdint.h>
#include "web_api.h"

// The Stick's side of an update over the internet (ARCHITECTURE.md section 16). It fetches the
// signed manifest over HTTPS and checks it with update.h. An install restarts first, and at boot,
// before the canvas, streams the image into the other app slot while it hashes it, then reboots
// into it. The new firmware marks itself valid only once MQTT has been up a minute. Until then a
// crash, a reset, or the loop watchdog makes the bootloader go back to the old slot, and so does a
// deadline 10 minutes after boot, which also catches a hang the watchdog doesn't see.
// Every URL is fixed config plus the signed version: nothing in a message or the manifest's
// unsigned keys picks where it downloads from.

enum class UpdatePhase : uint8_t { Idle, Check, Avail, Down, Verify, Fail };
constexpr const char* UPDATE_PHASE_NAMES[] = {"idle", "check", "avail", "down", "verify", "fail"};

// setup(), after the pet loads: reads the floor, and notes an update that didn't start.
void updateBoot();
// setup(), before the canvas: runs the install the last boot restarted for. Returns only if it
// failed, or if there was none.
void updateBootInstall();
// Each loop, with whether MQTT is up. A minute after MQTT first came up, with the loop still
// running, marks a new image valid and raises fwfloor to this version. Once per boot.
void updateWatch(bool mqttUp);
// A new image that hasn't marked itself valid yet. The Stick stays awake meanwhile, since a deep
// sleep's wake skips the bootloader's rollback and restarts the deadline.
bool updatePendingVerify();

// A command from tama/<id>/action. A check waits until the screen dims (its signature check holds
// the loop for about 390 ms, so never during play). An install starts at the next loop.
void updateCommand(const UpdateCommand& c);
bool updateCheckWanted();
bool updateInstallWanted();
// An install wanted that may restart now. `arriving`: a note or a voice is coming in, which holds it
// (updateInstallHolds()). Logs the hold once.
bool updateInstallReady(bool arriving);
// Blocks the loop, and drops the MQTT link first, so one TLS session runs at a time.
void updateCheck();
// Refuses a version other than the last check's, one that already failed unless the command said
// "retry", a second install within a minute, and any while this image is pending verify, and on
// battery under 50 %. Otherwise restarts to install at boot.
void updateInstall();

UpdatePhase updatePhase();
const char* updateProblem();  // why the last check or install failed, "" if none did
Firmware    updateFirmware();

#ifdef TAMA_TEST_HOOK
// The test hook's T: restarts, then at boot, as an install would, streams the first 1,371,328 bytes
// of a large file on another github.io site through the same pinned roots into the other slot,
// and throws them away. Prints the time, the lowest heap, and the smallest largest-block.
void updateTimingAtBoot();
#endif
