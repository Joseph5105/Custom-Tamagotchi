#include <M5Unified.h>
#include <esp_sleep.h>
#include "input.h"
#include "power.h"
#include "settings.h"

constexpr uint32_t WAKE_EVERY_S = 3600;                // the timer wake, to check on the pet
constexpr IdleTimes FAST_TIMES = {3000, 6000, 10000};  // test hook f
constexpr uint32_t FAST_WAKE_EVERY_S = 60;
constexpr gpio_num_t BUTTON_A = GPIO_NUM_37;           // low while pressed. M5Unified sets no wake pin
                                                       // for the StickC Plus, so power arms it

// The test hook's overrides. RTC memory keeps them through deep sleep. A reset clears them.
RTC_DATA_ATTR static bool fast = false;
RTC_DATA_ATTR static bool unplugged = false;

static Idle idle = idleBegin(IDLE_TIMES, 0, false, false);
static PowerState shown = PowerState::Awake;  // what the screen shows

static void show(PowerState s) {
  if (s == PowerState::Off) {
    M5.Display.sleep();  // backlight off (the AXP192's LDO2) and the panel asleep
  } else {
    if (shown == PowerState::Off) M5.Display.wakeup();
    const uint8_t level = s == PowerState::Dim ? 0 : settings.brightnessLevel;  // dim: the lowest
    M5.Display.setBrightness(BRIGHTNESS_PCT[level] * 255 / 100);
  }
  shown = s;
}

Wake powerBoot() {
  const uint32_t causes = esp_sleep_get_wakeup_causes();  // a bit per wake source: both can fire
  const Wake wake = causes & BIT(ESP_SLEEP_WAKEUP_EXT0)  ? Wake::Button
                  : causes & BIT(ESP_SLEEP_WAKEUP_TIMER) ? Wake::Timer
                                                         : Wake::Reset;
  if (wake == Wake::Timer) M5.Display.setBrightness(0);  // M5.begin() keeps this level
  return wake;
}

void powerBegin(Wake wake, bool screenOn) {
  idle = idleBegin(fast ? FAST_TIMES : IDLE_TIMES, millis(), !screenOn, wake == Wake::Button);
  show(idle.state);
}

PowerState powerUpdate(InputEvents& in, uint32_t nowMs, bool stayAwake) {
  const bool events = in.aClick || in.aHold || in.bPress || in.pwrClick;
  if (idleStep(idle, nowMs, events, in.held, !powerOnUsb() && !stayAwake)) {
    in.aClick = in.aHold = in.bPress = in.pwrClick = false;  // the press only woke the screen
  }
  if (idle.state != shown && idle.state != PowerState::Sleep) {
    show(idle.state);
    Serial.printf("Power: %s\n", POWER_NAMES[static_cast<uint8_t>(idle.state)]);
  }
  return idle.state;
}

void powerSleep() {
  const uint32_t wakeAfterS = fast ? FAST_WAKE_EVERY_S : WAKE_EVERY_S;
  Serial.printf("Power: sleep, wake on A or in %lu s\n", (unsigned long)wakeAfterS);
  Serial.flush();
  // The AXP192 stays on through deep sleep. Its 3.3 V rail keeps the ESP32 and the RTC running,
  // and LDO3 keeps the panel powered so M5.begin() can find it at the next boot. The rest is off.
  M5.Power.setExtOutput(false);        // the 5 V boost for the HAT and Grove pins
  M5.Power.Axp192.setAdcState(false);  // its voltage and current meters
  esp_sleep_enable_ext0_wakeup(BUTTON_A, 0);
  M5.Power.deepSleep(uint64_t(wakeAfterS) * 1000000, false);  // panel and backlight off, then sleep
}

void powerKeepAwake(uint32_t nowMs) { idle.lastPressMs = nowMs; }

void powerApplyBrightness() { show(shown); }

PowerState powerState() { return idle.state; }

bool powerOnUsb() { return !unplugged && M5.Power.Axp192.isVBUS(); }

void powerFast() {
  fast = true;
  idle = idleBegin(FAST_TIMES, millis(), false, false);  // the short timers count from now
}

void powerUnplugged() { unplugged = true; }
