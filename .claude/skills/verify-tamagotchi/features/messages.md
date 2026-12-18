# Notes from the phone (13b: the trip and the storage)

The page will send a note, a 127 × 96 picture with 256 colors (12,704 B), on `tama/<id>/msg` as 13 chunks: a 12-byte header (kind u8, count u8, index u16, id u32, crc32 u32, little-endian) and 1,024 B, 416 B in the last. The Stick checks each chunk, writes it into one of 4 slots of 16 KB in the first 64 KB of the spiffs partition (0x3D0000), and keeps the note once every chunk is in and the CRC read back from flash matches. The slot's header goes in last, so a note cut off halfway never shows. `[state]` and the retained state on `tama/<id>/state` gain `notes` (unread) and `read` (the newest read note's id). Nothing shows on the screen yet: 13c adds the bubble.

## Sub-features

- `note-arrives`: 13 chunks from the `phone` login print 12 `Msg: stored, chunk <i> of <id>, ... ms, notes=<n>` lines and one `Msg: complete`. `notes=` goes up by one in `[state]` and in the retained state.
- `note-cost`: each line carries the time the flash took. `loop_ms` stays at or under 400 and `heap_min` at or over 61,440 B.
- `survives-reset`: boot prints `Notes: <k> kept, <u> unread, loaded in <ms> ms` with the note in it.
- `refused`: a truncated chunk, a voice chunk (kind 2, until M15), a wrong count, a wrong size, and a note whose CRC is wrong print `Msg: too short`, `bad kind`, `bad count`, `bad size` and `bad crc`. Nothing is kept.
- `cut-off`: a reset while chunks still come in. After the boot the note is not kept, the others are, the pet loads, and the chunks the broker delivers again never complete.
- `read`: the hook's `r` marks the newest unread note read: `Notes: read, read=<id>, notes=<n>`. Survives a reset.
- `ring`: a fifth note replaces the oldest.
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

- `msg_check.py` prints one `== PASS` line per sub-feature above, in about 5 minutes. It masks the broker, the logins and the Stick's id as online_check.py does.
- By hand, `r` and `?` work without the broker: `DRIVE --reset 'send:r' 'expect:Notes: ' 'send:?' 'expect:notes='`.

## Gotchas

- One chunk per loop: PubSubClient reads one message per `mqtt.loop()`, so 13 chunks take at least 13 loops.
- Each chunk's first touch of a 4 KB sector erases it, which holds the loop for that time. The `ms` in each `Msg:` line shows it.
- A note cut off by a reset or a deep sleep is lost, and the sender has to send it again. 13c's page shows "Delivered" only once the state's `notes` counts it.
- A packet over 1,100 B (MQTT_BUFFER) is read through and dropped by PubSubClient, with no `Msg:` line. At QoS 1 it is never acknowledged, so the broker sends it again on each reconnect.
