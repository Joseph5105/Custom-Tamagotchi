# Voice messages (15b)

The giver records up to 10.77 s on the online page, which sends it as an IMA ADPCM clip at 12 kHz in up to 64 chunks of kind 2 on `tama/<id>/msg` (ARCHITECTURE.md section 17, "Voice"). The Stick keeps one voice in the spiffs partition's second 64 KB (0x3E0000). A new voice is written at the end of that region the kept one isn't at, and replaces it when its CRC checks and its header is written. While a voice waits unheard, a speech bubble shows in the pet screen's top right corner, and a new one chimes if the screen is on. A on the pet screen (or Listen on the bar, there while a voice is kept) plays it through the SPK2 Hat while the cat's mouth moves with its loudness, and marks it heard. `[state]` and the retained state gain `voice` (the kept voice's id, 0 for none) and `heard` (that id once she has listened, else 0). The page shows Sent, Delivered when `voice` is its id, and Heard ✓ when `heard` is.

## Sub-features

- `boot`: boot prints `Voice: none kept, loaded in <ms> ms`, or `Voice: kept <id>, heard|unheard, <n> B, loaded in <ms> ms`. `Voice: off, ...` means the partition table isn't `min_spiffs.csv`.
- `arrives`: the hook's `v` feeds the 12 kHz spike clip (30,212 B, 4.96 s) through the MQTT message handler, one chunk a loop: 29 lines `Msg: stored, voice chunk <i> of <id>, <n> B, <ms> ms, <e> erased, voice=<kept>`, one `Msg: complete, voice chunk 29 of <id>, 528 B, ...`, 8 sectors erased in all, then `Voice: new <id>, chime`. `[state]` shows `voice=<id> heard=00000000`, and the pet screen the speech bubble.
- `listen`: the hook's `l` (as A on the pet screen while the bubble shows) prints `Voice: play 12000 Hz, 59574 samples, 4964 ms, 30212 B, vol <v>`, then `Voice: listen <id>, heard=<id>`, and about 5 s later `Voice: done 12000 Hz, <ms> ms after play, loop_max <ms> ms, dry <n>`. `[state]` shows `heard=<id>`, and the bubble is gone. While it plays, `[state]` shows `scene=talk`, and a shot's header ends with `scene=talk t=<ms> mouth=open|shut level=<n>`. `l` again plays it again, and with none kept prints `Voice: none to listen` and buzzes low.
- `survives-reset`: after a reset, `Voice: kept <id>, heard, 30212 B` (or `unheard`) and the same `voice=` and `heard=`.
- `either-end`: a second `v` goes to the other end of the region: its chunks erase 8 sectors, the kept voice stays playable until `Msg: complete`, and then `voice=` names the new one, unheard. A third goes back to the first end.
- `broker`: `voice_check.py` sends a clip with the `phone` login as the page does, and the retained state shows `voice` and then `heard`. With `--port`, it also checks the Stick's lines and listens with `l`. A redelivery of the same clip prints `Msg: duplicate ... 0 erased` for every chunk and changes nothing.
- `checkin`: on battery (`u`, `f`), the Stick sleeps, `voice_check.py` sends, and the timer wake takes every chunk before it sleeps again: `Voice: new <id>, no chime, the screen is off`, and `Check-in: ended at <ms>` at most 60,000 ms after the wake while chunks keep coming within 5 s of each other.
- `stop-under-erase`: a voice longer than 5.3 s (more than 8 sectors) sent while the kept one plays, and the kept one at the region's start: the first erase reaches it, so `Voice: stopped` prints before that chunk's `Msg:` line, and `Voice: done ..., stopped`.
- `page`: `voice_page_check.py`, with no Stick and no broker: the page's encoder against `tools/voice_encode.py`, Record, Preview, Send, the receipts, the limits, and the Stick's own page.

## How to get to it (user POV)

- On the online page (the Pages URL), the Voice section: Record, Stop (or the countdown runs out at 10.77 s), Preview, Re-record, Send. Below, the last voice sent: Sent, Delivered, Heard ✓ with her time. The Stick's own page shows only "Voice messages are recorded on the online page, not on the Stick's Wi-Fi."
- On the Stick, the speech bubble in the top right corner of the pet screen. A plays it. B opens the bar, whose speech-bubble item (Listen) plays it again later.

## Driving it with drive.py

Preconditions:

- The test build with the SPK2 Hat on. Without the Hat the Stick is silent, and every line still prints.
- `v` and `l` need no Wi-Fi or broker. `voice_check.py` needs the Stick Online, joined to the home Wi-Fi with the broker saved, `.claude/online.env` with `PHONE_USER` and `PHONE_PASS`, and the MQTT venv from SKILL.md.
- The recipes change nothing in NVS. The voice stays in the spiffs partition, so copy all 128 KB first and write it back after (both at the default baud):

```bash
~/.platformio/packages/tool-esptool/esptool --port /dev/cu.usbserial-<id> --after no-reset read-flash 0x3D0000 0x20000 .claude/verify-evidence/spiffs-voice.bin
~/.platformio/packages/tool-esptool/esptool --port /dev/cu.usbserial-<id> --after no-reset write-flash 0x3D0000 .claude/verify-evidence/spiffs-voice.bin
```

By hand, with no broker:

```bash
DRIVE --reset --log .claude/verify-evidence/voice-$(date +%Y%m%d-%H%M%S).log --timeout 20 \
  'expect:Voice: ' 'send:v' 'expect:Msg: complete, voice chunk 29 of' 'expect:Voice: new' \
  'send:?' 'expect:voice=' 'shot:.claude/verify-evidence/voice-bubble.png' \
  'send:l' 'expect:Voice: play 12000 Hz' 'expect:Voice: listen' 'wait:1' 'shot:.claude/verify-evidence/voice-talk.png' \
  'expect:Voice: done' 'send:?' 'expect:heard='
```

Through the broker (outside the sandbox, from the repo root):

```bash
.claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/voice_check.py --env <main checkout>/.claude/online.env --port /dev/cu.usbserial-<id>
.claude/mqtt-venv/bin/python .claude/skills/verify-tamagotchi/scripts/voice_check.py --env <main checkout>/.claude/online.env --clip <recording.wav> --heard-wait 300
```

The first presses `l` itself. The second sends any WAV or AIFF (encoded at 12 kHz, at most 10.77 s) and waits 5 minutes for her A. Each prints one `== PASS` line per check (`delivered`, `heard`, `redelivered`) and masks the broker, the logins and the Stick's id.

The page, with no Stick (outside the sandbox: Chrome won't start inside it), with a Python that has Playwright:

```bash
<python with playwright> .claude/skills/verify-tamagotchi/scripts/voice_page_check.py
```

## Gotchas

- The bubble shows only while the voice is unheard. The bar's Listen stays while one is kept, heard or not.
- A press that wakes the screen, from dim, off, or deep sleep, only wakes it (main.cpp clears it). The next A plays the voice.
- A clip playing keeps web actions queued and the stage jingle quiet: a jingle's rest stops the speaker, which would cut the voice.
- A voice longer than 5.3 s can't sit beside the kept one. If the kept one is at the region's start, the new voice drops it at its first chunk. If it is at the end, the new one drops it when its erases reach it. Until the new one completes she has no voice, and if it never completes, none.
- `v` and `voice_check.py` share the voice start limit with no one else: 4 starts, then 1 every 5 minutes. A fifth `v` within a minute prints `Msg: throttled, voice chunk 0 ...` and erases nothing. A reset gives a full limit.
- The serial lines name the voice's id, which the page makes at random. They never name the Stick's id.
