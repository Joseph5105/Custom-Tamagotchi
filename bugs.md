# Bugs

A diagnostic of main at `6280aa8`, made on 2026-12-26. Every finding was checked against the source. Security risks are in [risk.md](risk.md).

**Checks run on that commit:**
- Both firmware builds pass. The normal build uses 71 % of its app slot.
- Native tests: 258 passed, 1 skipped.
- `security-check.py --secrets`: 9/9.
- Doc links: 137 checked, 0 broken.

**Overall:** none of these can kill the pet. B1 can lose the save in a rare case. The rest lose a message or an action, or show something stale on the page.

| # | Bug | Severity | Area | Status |
|---|---|---|---|---|
| B1 | A boot-time NVS wipe loses the pet | Medium | Firmware, storage | Fixed #50 (device: NVS erased, pet restored from the mirror with its floor) |
| B2 | Actions past the queue's 4 are acked, then dropped | Low | Firmware, MQTT | Fixed #48 (device: 6th action resent at reconnect) |
| B3 | An oversized QoS 1 message is never acked, so it comes back forever | Low | Firmware, MQTT | Fixed #48 (unit test) |
| B4 | An install restart abandons a note or voice that is arriving | Low | Firmware, update | Fixed #50 (unit test; needs a published release to see on device) |
| B5 | Deep sleep can cut off a voice that is arriving | Low | Firmware, power | Fixed #50 (device: sleep waited 6 s for the voice) |
| B6 | A failed state publish counts as sent | Low | Firmware, MQTT | Fixed #48 |
| B7 | The Stick ignores failed subscribes | Low | Firmware, MQTT | Fixed #48 (write failures; a SUBACK refusal is still unseen) |
| B8 | The page ignores a refused subscribe and waits forever | Low | Page | Fixed #49 |
| B9 | A new login keeps the old Stick's topics | Low | Page | Fixed #49 |
| B10 | The microphone stays on if the recorder fails to start | Low | Page | Fixed #49 |
| B11 | A state without a `can` list freezes the buttons | Low | Page | Fixed #49 |
| B12 | The search verdict can replace "Lost the broker" | Low | Page | Fixed #49 |
| B13 | Overlapping polls can show an older state | Low | Page | Fixed #49 |
| B14 | `decodeSave` doesn't range-check stats and poops | Low | Firmware, storage | Fixed #50 |
| B15 | The `scene-feed` device check runs 61 ms against a 60 ms budget | Low | Test | Open |
| B16 | Listen right after a wake stutters while MQTT connects | Low | Firmware, voice | Open |
| B17 | The first action holds about 9 KB of heap for good, so update checks run near 60 KB | Low | Firmware, memory | Open |

## B1. A boot-time NVS wipe loses the pet

- **Where:** the Arduino core, `cores/esp32/esp32-hal-misc.c` `initArduino()`, which runs before `setup()`.
- **What happens:** if `nvs_flash_init()` returns `ESP_ERR_NVS_NO_FREE_PAGES` or `ESP_ERR_NVS_NEW_VERSION_FOUND`, the core erases the whole NVS partition. The pet, `petold`, `held`, the Wi-Fi and broker logins and `fwfloor` are all gone, and the Stick boots a new egg with no Wi-Fi. `NEW_VERSION_FOUND` is what an older firmware sees after it rolls back from one built on a newer ESP-IDF. `petold` can't help, because the bytes are erased before `loadPet()` runs.
- **Fix:**
  - Keep `espressif32` pinned across over-the-air releases, as a written release rule.
  - Mirror the 33-byte save in the unused part of the spiffs partition, and restore from it when NVS has no `pet`.
- **Note:** [ARCHITECTURE.md 14b](ARCHITECTURE.md#14b-setup-with-only-her-wi-fi) assumes `petold` covers an NVS format change. It doesn't.

## B2. Actions past the queue's 4 are acked, then dropped

- **Where:** `lib/PubSubClient/src/PubSubClient.cpp` (PUBACK is sent after every callback), and `src/net.cpp` `onMessage()`, which discards the status `message()` returns. The queue holds 4 (`include/web_api.h`).
- **What happens:** five or more actions queued while the Stick slept arrive one per loop at reconnect. While the first runs its scene, the queue fills, and the fifth gets 503. The broker has its ack, though, so it never comes again. A note or voice chunk that fails to write to flash (500) is lost the same way.
- **Fix:** let the callback return whether it took the message, and send PUBACK for QoS 1 only when it did.

## B3. An oversized QoS 1 message is never acked

- **Where:** `lib/PubSubClient/src/PubSubClient.cpp` `readPacket()`: past the buffer size it sets `len = 0`, so `loop()` skips the PUBACK.
- **What happens:** a message over about 1,100 bytes on `.../msg` (from a page bug, say) is dropped with no ack. The broker sends it again at every reconnect, forever, and it holds a slot in the session's in-flight window.
- **Fix:** still send a PUBACK for a QoS 1 packet dropped for its size.

## B4. An install restart abandons a note or voice that is arriving

- **Where:** `src/update_ota.cpp` `updateInstall()`, and its call in `src/main.cpp`.
- **What happens:** the install restarts without checking `notesAssembling()` or `voicesAssembling()`. The chunks already acked are gone. The rest arrive after boot as orphans, the message never completes, and the page stays on "Sent".
- **Fix:** hold the install until nothing is assembling, for up to `NOTE_IDLE_MS`.

## B5. Deep sleep can cut off a voice that is arriving

- **Where:** `src/main.cpp`, the `stayAwake` input to `powerUpdate`. The assembly lives only in RAM (`include/messages.h`).
- **What happens:** on a lit session, sleep waits for network stations, timer-wake check-ins and a pending firmware, but not for a message that is arriving. If the idle timer runs out mid-voice, the Stick sleeps. The chunks the broker sends after the next wake are refused as orphans, because chunk 0 was already taken. The window is small, since the idle timers are long and a voice takes a few seconds.
- **Fix:** add `notesAssembling() || voicesAssembling()` to `stayAwake`.

## B6. A failed state publish counts as sent

- **Where:** `src/net.cpp` `publishState()`.
- **What happens:** `mqtt.publish()` can return false on a partial write, but `sent`, `sentFw` and `sentAtMs` are updated anyway. The page shows the old state until the pet changes or 60 s pass.
- **Fix:** update those three only when `publish()` returns true.

## B7. The Stick ignores failed subscribes

- **Where:** `src/net.cpp` `linkConnect()`.
- **What happens:** the return values of both `subscribe()` calls are ignored, and SUBACK is never checked. On a fresh session, if a SUBSCRIBE write fails, the link reports "up" and publishes state but never receives actions, until it drops.
- **Fix:** if either `subscribe()` returns false, call `linkRetryLater`.

## B8. The page ignores a refused subscribe

- **Where:** `data/app.js`, `client.subscribe` with no callback.
- **What happens:** a login without ACL rows gets SUBACK 0x80, for example `her` before its rules are set. The page still shows "Waiting for the Stick…" forever, with no error.
- **Fix:** pass a callback, and on a granted QoS of 128 stop with "This login can't read the Stick".

## B9. A new login keeps the old Stick's topics

- **Where:** `data/app.js` `connect()`: it resets `link` but not `topics`.
- **What happens:** after logging in again with the Stick id empty, the search's `tama/+/online` subscription brings back the old Stick's retained flag. It still matches `topics.online`, so `link.online` is set from the wrong Stick.
- **Fix:** set `topics = null` in `connect()`.

## B10. The microphone stays on if the recorder fails to start

- **Where:** `data/app.js`, the Record handler.
- **What happens:** `getUserMedia` succeeds, then `new MediaRecorder()` or `start()` throws (an older Safari, or no supported format). The catch never stops the stream, so the mic indicator stays on until the tab closes.
- **Fix:** in the catch, stop the stream's tracks when the stream exists.

## B11. A state without a `can` list freezes the buttons

- **Where:** `data/app.js`, `can = pet.can` and `can.includes`.
- **What happens:** one state whose `can` isn't an array makes `updateButtons()` throw on every paint. The buttons freeze until reload. Over the local Wi-Fi the throw lands in `refresh()`'s catch and shows "Can't reach the Stick", which is wrong.
- **Fix:** `can = Array.isArray(pet.can) ? pet.can : []`.

## B12. The search verdict can replace "Lost the broker"

- **Where:** `data/app.js`, the 2 s search timer.
- **What happens:** the timer fires even if the connection dropped in the meantime, and shows "No Stick has used this broker yet" in place of "Lost the broker". The next reconnect searches again, so this corrects itself.
- **Fix:** skip the verdict unless `client.connected`.

## B13. Overlapping polls can show an older state

- **Where:** `data/app.js`, the 3 s poll and the refresh 300 ms after a tap.
- **What happens:** the two requests overlap, and the older reply can land last. The page then shows the state from before the tap, and the button's hold can end early. This only happens over the Stick's local Wi-Fi.
- **Fix:** number each request and drop a reply older than the newest one shown.

## B14. `decodeSave` doesn't range-check stats and poops

- **Where:** `src/save_format.cpp` `decodeSave()`.
- **What happens:** a save with a valid CRC but `poops=200` or `fullness=250` loads as it is. The pet screen draws more poop icons than fit, over the voice bubble, and the stats screen draws bars wider than full. Nothing crashes, because stage and form are checked before any table lookup. Only a future firmware bug could write such a save.
- **Fix:** clamp the stats to `STAT_MAX` and poops to `MAX_POOPS` in `decodeSave`.

## B15. `scene-feed` runs 61 ms against a 60 ms budget

- **Where:** `.claude/skills/verify-tamagotchi/scripts/regress.py`, the `scene-feed` check.
- **What happens:** the slowest loop during the feed scene measures 61 ms, 3 runs out of 3, on main as well as on the #44 branch, so it predates that work. No one has seen a visible stutter. The cause is unknown.
- **Fix:** find out which draw the extra millisecond comes from before changing the budget.

## B16. Listen right after a wake stutters while MQTT connects

- **Where:** the loop during the broker's TLS connect, and `voice` playback.
- **What happens:** pressing A just after a timer wake played the voice while MQTT was connecting. The loop blocked for 1,514 ms and the audio ran dry twice. Seen once on the Stick during the B5 run (2026-12-26). When MQTT is already up, playback is clean (`dry 0`).
- **Fix:** don't start a connect while a voice is playing, or wait to play until the link settles.

## B17. The first action holds about 9 KB of heap for good

- **Where:** unknown. Something allocated on the first action or scene.
- **What happens:** on main's own build, heap after a reconnect is 91 KB until the first action. After it, the heap stays at 82 KB, and an update check's lowest point falls from 66 to 70 KB to about 60 KB. With #48's extra root certificate it reaches 54 to 60 KB. Every handshake still succeeded, and the update download itself runs after a reboot with about 135 KB. It isn't a leak: the number holds steady after the first drop.
- **Fix:** find the allocation (a heap trace around the first action) and free it, or make it static.
