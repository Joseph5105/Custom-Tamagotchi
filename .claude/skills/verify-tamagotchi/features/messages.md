# Notes from the phone (13b: the trip and the storage)

The page will send a note, a 127 × 96 picture with 256 colors (12,704 B), on `tama/<id>/msg` as 13 chunks: a 12-byte header (kind u8, count u8, index u16, id u32, crc32 u32, little-endian) and 1,024 B, 416 B in the last. The id is never 0, so 13c's page starts ids at 1. The Stick checks each chunk, writes it into one of 4 slots of 16 KB in the first 64 KB of the spiffs partition (0x3D0000), and keeps the note once every chunk is in and the CRC read back from flash matches. At most 3 notes are kept, so a note always comes into a slot that holds none, and the oldest goes only when a new one completes. At most 4 notes start at once, then 1 every 5 minutes; a chunk 0 over that prints `Msg: throttled` and erases nothing. The slot's header goes in last, so a note cut off halfway never shows. `[state]` and the retained state on `tama/<id>/state` gain `notes` (unread) and `read` (the newest read note's id, 0 for none). `read` names only the newest read note: after reading note 3 then note 2, it stays note 3's id. So 13c's page marks every note sent up to it as read, not each one by itself. Nothing shows on the screen yet: 13c adds the bubble.

## Sub-features

- `note-arrives`: 13 chunks from the `phone` login print 12 `Msg: stored, chunk <i> of <id>, <n> B, <ms> ms, <e> erased, notes=<n>` lines and one `Msg: complete`. `notes=` goes up by one in `[state]` and in the retained state.
- `note-cost`: each line carries the time the flash took and the sectors it erased. `loop_ms` stays at or under 400, `heap_min` at or over 61,440 B, and `heap_block` doesn't drop. `heap_block` is 42,996 B with MQTT up, on `main`'s build as well, so it isn't held to 61,440.
- `survives-reset`: boot prints `Notes: <k> kept, <u> unread, loaded in <ms> ms` with the note in it.
- `refused`: a truncated chunk, a chunk of kind 3 (2 is a voice since 15b: [voice.md](./voice.md)), a wrong count, a wrong size, id 0, and a note whose CRC is wrong print `Msg: too short`, `bad kind`, `bad count`, `bad size`, `bad id` and `bad crc`. Nothing is kept.
- `cut-off`: a reset while chunks still come in. After the boot the note is not kept, the others are, the pet loads, and each chunk the broker delivers again prints `Msg: orphan`: only chunk 0 starts a note, so a note whose start is gone erases no slot.
- `read`: the hook's `r` marks the newest unread note read: `Notes: read, read=<id>, notes=<n>`. Survives a reset.
- `idle`: a note that stops after chunk 3 is dropped 120 s later (`NOTE_IDLE_MS`): chunk 4 then prints `Msg: orphan`.
- `ring`: after a reset, 4 notes. The 3 kept are the newest, and the read note goes once the 4th completes.
- `orphans`: with every place full, chunks 5 to 12 of a note never started print `Msg: orphan`, and a reset still shows `Notes: 3 kept`.
- `flood`: after a reset, chunk 0s with fresh ids as fast as the broker takes them for 60 s. The first 4 print `Msg: stored ... 1 erased`, every later one `Msg: throttled ... 0 erased`. A reset shows the same `Notes:` line, `notes=` and `read=`. `loop_ms` stays at or under 400 and `heap_min` at or over 61,440 B.
- `checkin`: on battery, a note sent while the Stick sleeps comes in at the next timer wake, which stays awake while chunks arrive, up to 20 s instead of 7.

## How to get to it (user POV)

- 13c's composer on the page sends a note. Until then only `msg_check.py` does.
- Nothing changes on the Stick's screen in 13b.

## Driving it with drive.py

Preconditions:

- The test build, Online, joined to the operator's home Wi-Fi with the broker saved, and `.claude/online.env` with `PHONE_USER` and `PHONE_PASS`. The venv from SKILL.md.
- The script changes nothing in NVS and starts no new pet. It leaves notes in the spiffs partition, so copy it first and write it back after (both at the default baud):

```bash
~/.platformio/packages/tool-esptool/esptool --port /dev/cu.usbserial-<id> --after no-reset read-flash 0x3D0000 0x10000 .claude/verify-evidence/spiffs-notes.bin
.claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/msg_check.py --env <main checkout>/.claude/online.env
~/.platformio/packages/tool-esptool/esptool --port /dev/cu.usbserial-<id> --after no-reset write-flash 0x3D0000 .claude/verify-evidence/spiffs-notes.bin
```

- `msg_check.py` prints one `== PASS` line per sub-feature above, in about 9 minutes (`idle` waits 2 of them, `flood` 1). It masks the broker, the logins and the Stick's id as online_check.py does.
- By hand, `r` and `?` work without the broker: `DRIVE --reset 'send:r' 'expect:Notes: ' 'send:?' 'expect:notes='`.

## Gotchas

- One chunk per loop: PubSubClient reads one message per `mqtt.loop()`, so 13 chunks take at least 13 loops.
- Each chunk's first touch of a 4 KB sector erases it, which holds the loop for that time. The `ms` and `erased` in each `Msg:` line show it.
- The start limit lives in RAM. A reset or a deep sleep gives a full 4 again, so a run that starts more than 4 notes in 5 minutes resets first (`ring`, `flood`).
- A note cut off by a reset or a deep sleep is lost, and the sender has to send it again from chunk 0. So is one with no chunk for 120 s. 13c's page shows "Delivered" only once the state's `notes` counts it.
- A packet over 1,100 B (MQTT_BUFFER) is read through and dropped by PubSubClient, with no `Msg:` line. At QoS 1 it is never acknowledged, so the broker sends it again on each reconnect.
