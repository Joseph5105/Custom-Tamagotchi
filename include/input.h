#pragma once

// One loop's worth of button events. Screens read these instead of M5.Btn*,
// so a test build can inject presses over serial (see TAMA_TEST_HOOK).
struct InputEvents {
  bool aClick;    // A, short press
  bool aHold;     // A, held 1 s
  bool bPress;    // B
  bool pwrClick;  // PWR, short press
  bool held;      // A or B is down now. Not an event: power uses it to wake the screen at once
  bool query;     // test hook only: print a [state] line
  bool timeWarp;  // test hook only: an hour passes for the pet
  bool minuteWarp; // test hook only: a minute passes for the pet
  bool newPet;    // test hook only: start a new pet, as a first boot does
  bool fastPower; // test hook only: power's timers count seconds (powerFast())
  bool unplugged; // test hook only: power acts as if on battery (powerUnplugged())
  bool webFeed;   // test hook only: POST /api/action {"action":"feed"}, without the radio
  bool webSetup;  // test hook only: POST /api/setup with a home Wi-Fi that doesn't exist
  bool mqttFeed;  // test hook only: {"action":"feed"} on tama/<id>/action, without the broker
  bool updateCheck;   // test hook only: {"cmd":"check"} on tama/<id>/action, without the broker
  bool updateInstall; // test hook only: {"cmd":"install"} for the version the last check found
  bool updateInstallOther; // test hook only: {"cmd":"install"} for a version the last check didn't find
  bool updateInstallRetry; // test hook only: updateInstall with "retry":true, as the page's Try again
  bool updateTiming;  // test hook only: restart, then time a real github.io download (updateTimingAtBoot())
  bool sleepNow;      // test hook only: deep sleep now, even while a new firmware is pending verify
  bool updateInstallJoinFails; // test hook only: updateInstall, and the boot join's first try fails
  bool hang;          // test hook only: the loop hangs, busy, forever
  bool slowLookup;    // test hook only: the next DNS lookup takes 21 s more (watched_tls.h)
  bool readNote;  // test hook only: mark the newest unread note read
  bool saveFromNewer; // test hook only: the pet's save becomes version 3, which this firmware can't read
  bool oldReadable;   // test hook only: petold becomes version 2, which this firmware reads
  uint8_t voiceClip;  // test hook only: 1, 2 or 3 plays 15a's spike clip at 8, 12 or 16 kHz, else 0
  bool voiceMsg;  // test hook only: the 12 kHz spike clip comes in as a voice message, a chunk a loop
  bool listen;    // test hook only: Listen, as A does while a voice message waits
  bool zhDemo;    // test hook only: show the sample Chinese screen, or leave it (i18nDemoShow())
  bool yes;       // test hook only: A at the setup question
  bool no;        // test hook only: B at the setup question
};

InputEvents readInput();  // call once per loop, after M5.update()
