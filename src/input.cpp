#include <M5Unified.h>
#include "display.h"
#include "input.h"

InputEvents readInput() {
  InputEvents in = {};
  in.aClick   = M5.BtnA.wasClicked();
  in.aHold    = M5.BtnA.wasHold();
  in.bPress   = M5.BtnB.wasPressed();
  in.pwrClick = M5.BtnPWR.wasClicked();
  in.held     = M5.BtnA.isPressed() || M5.BtnB.isPressed();

#ifdef TAMA_TEST_HOOK
  // Test build only: one serial character = one button event.
  //   a = A click, A = A hold, b = B press, p = PWR click, ? = print state,
  //   t = time warp (the pet lives an hour), m = the pet lives a minute,
  //   n = new pet, or B while the setup question shows (it takes every event, so no new pet),
  //   y = A at the setup question, and nothing elsewhere,
  //   f = power's timers in seconds, u = power acts as if unplugged (both last until a reset),
  //   w = the web app posts {"action":"feed"}, through the same code as a POST over Wi-Fi
  //   h = the setup form posts the home Wi-Fi tama-test-nonexistent, as w does for an action
  //   q = the broker sends {"action":"feed"} on tama/<id>/action, through the same code as MQTT
  //   K = the broker sends {"cmd":"check"}, U = {"cmd":"install"} for the version K found,
  //   V = {"cmd":"install"} for 100 above the version K found (or 100, before any check),
  //   R = U with "retry":true, which may install the version that last failed (fwfail),
  //   T = restart, then time a 1.37 MB download from github.io into the other slot, as an install
  //   would, and throw it away, Z = deep sleep now, whatever keeps the Stick awake
  //   r = the newest unread note is read, as 13c's Read will mark it
  //   s = print the canvas as the last loop drew it (tools/shot.py makes it a PNG)
  //   J = U, but the install's first Wi-Fi join at boot fails, as a router refusing it once does
  //   H = the loop hangs, busy on its core, until something resets the Stick
  //   L = the next connect's DNS lookup takes 21 s more, as three DNS servers timing out do
  //   X = the pet is saved, then its save becomes version 3, as a newer firmware's that this one
  //   can't read, O = petold's save becomes version 2 again, as if this firmware were the newer one
  //   1, 2, 3 = play 15a's spike clip, the same phrase at 8, 12 and 16 kHz (src/main.cpp)
  //   v = the 12 kHz spike clip comes in as a voice message: one chunk a loop on tama/<id>/msg,
  //   through the same code as MQTT, l = Listen: play the kept voice and mark it heard, as A does
  //   c = the sample Chinese screen shows, and the screen under it doesn't run, until the next c
  // One event per loop, so a burst like "bbb" acts as three separate presses.
  if (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 'a': in.aClick = true;   break;
      case 'A': in.aHold = true;    break;
      case 'b': in.bPress = true;   break;
      case 'p': in.pwrClick = true; break;
      case '?': in.query = true;    break;
      case 't': in.timeWarp = true; break;
      case 'm': in.minuteWarp = true; break;
      case 'n': in.newPet = in.no = true; break;
      case 'y': in.yes = true;      break;
      case 'f': in.fastPower = true; break;
      case 'u': in.unplugged = true; break;
      case 'w': in.webFeed = true;  break;
      case 'h': in.webSetup = true; break;
      case 'q': in.mqttFeed = true; break;
      case 'K': in.updateCheck = true; break;
      case 'U': in.updateInstall = true; break;
      case 'V': in.updateInstallOther = true; break;
      case 'R': in.updateInstallRetry = true; break;
      case 'T': in.updateTiming = true; break;
      case 'Z': in.sleepNow = true; break;
      case 'J': in.updateInstallJoinFails = true; break;
      case 'H': in.hang = true;     break;
      case 'L': in.slowLookup = true; break;
      case 'r': in.readNote = true; break;
      case 'X': in.saveFromNewer = true; break;
      case 'O': in.oldReadable = true; break;
      case '1': case '2': case '3': in.voiceClip = c - '0'; break;
      case 'v': in.voiceMsg = true; break;
      case 'l': in.listen = true;   break;
      case 'c': in.zhDemo = true;   break;
      case 's': break;
      default: return in;  // ignore newlines and anything else
    }
    Serial.printf("[hook] %c\n", c);
    if (c == 's') displayShot();
  }
#endif

  return in;
}
