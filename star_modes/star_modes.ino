// star_modes.ino: Christmas Star with a list of modes (Rings, Breathe, Glow, Radiate, Fill).
// The B (BOOT) button on the XIAO steps through the mode list below. The current mode is
// saved in flash and comes back after unplugging. All LED output goes through star_hw, which
// enforces the Section 6 rules of star_hardware_prompt.md. After an LED fault, LED power
// stays off and the XIAO's user LED stays on until a reboot.
//
// Board: XIAO_ESP32S3 (esp32 core 3.3.10), default options. Library: FastLED 3.10.3.
// led_map.h is generated from led_map.csv: python tools/gen_led_map.py star_modes/led_map.h
// To change the modes or the look, edit the colors, the mode list and the effect settings
// below, then compile and upload again.

#include <FastLED.h>
#include <Preferences.h>
#include <math.h>

#include "led_map.h"
#include "star_hw.h"

static_assert(led_map::kLedCount == star::kLedCount, "led_map.h and star_hw.h disagree on the LED count");

struct Rgb {
  uint8_t r, g, b;
};

enum class Effect : uint8_t { Rings, Radiate, Breathe, Glow, Fill };

struct Mode {
  Effect effect;
  Rgb color;
  uint32_t timeMs;  // Rings, Radiate and Fill: per ring. Breathe: per breath. Glow: not used.
  const char* name;
};

// ---- Colors (approved December 7, 2026) ----
constexpr Rgb kGold = {184, 134, 11};    // the printed gold, #B8860B
constexpr Rgb kWhite = {110, 110, 110};  // about the same current as the gold

// ---- Mode list: the B button steps through it in order ----
constexpr Mode kModes[] = {
    {Effect::Rings, kGold, 2000, "Rings, gold"},
    {Effect::Radiate, kGold, 2000, "Radiate, gold"},
    {Effect::Breathe, kGold, 6000, "Breathe, gold"},
    {Effect::Fill, kGold, 2000, "Fill, gold"},
};
constexpr uint8_t kModeCount = sizeof(kModes) / sizeof(kModes[0]);

// ---- Effect settings (approved December 7, 2026) ----
// Breathe, Glow and Fill light the whole star, so they top out at kWholeStarPct of the color:
// all 150 LEDs at 36 % draw what ring 1 alone draws at full.
constexpr uint8_t kWholeStarPct = 36;
constexpr uint32_t kSweepPauseMs = 1000;   // Rings and Radiate: dark pause after each sweep
constexpr float kBreatheLow = 0.3f;        // Breathe dims to 30 % of its top, as seen by the eye
constexpr uint32_t kFillHoldMs = 2000;     // Fill: the full star holds this long,
constexpr uint32_t kFillFadeOutMs = 2000;  // then fades out over this long,
constexpr uint32_t kFillDarkMs = 1000;     // then stays dark this long
constexpr float kGamma = 2.2f;             // makes fades look even to the eye
constexpr uint32_t kFrameMs = 20;          // 50 frames per second
constexpr uint32_t kDebounceMs = 50;       // B button
constexpr uint32_t kVbusCheckMs = 100;     // the lowest VBUS is tracked while a mode runs

constexpr uint8_t kPinButton = 0;  // the XIAO's B (BOOT) button, LOW while pressed
constexpr uint8_t kRings = led_map::kRingCount;

// Brightest frame of a mode: Rings and Radiate peak with ring 1, the largest ring, alone at
// full; the other effects peak with every LED at kWholeStarPct. With gamma >= 1 a crossfade
// never draws more than the brighter of its two rings. star::sendFrame() enforces the cap anyway.
constexpr uint32_t peakSum(const Mode& m) {
  return (m.effect == Effect::Rings || m.effect == Effect::Radiate)
             ? (uint32_t)led_map::kRingLen[0] * (m.color.r + m.color.g + m.color.b)
             : (uint32_t)star::kLedCount * (m.color.r + m.color.g + m.color.b) * kWholeStarPct / 100;
}

constexpr bool allModesUnderCap() {
  for (const Mode& m : kModes) {
    if (peakSum(m) > star::kCapSum) return false;
  }
  return true;
}
static_assert(allModesUnderCap(), "a mode in the list would go over the rule 1 cap");

constexpr bool allTimesSet() {
  for (const Mode& m : kModes) {
    if (m.effect != Effect::Glow && m.timeMs == 0) return false;
  }
  return true;
}
static_assert(allTimesSet(), "every mode except Glow needs a time above 0");
static_assert(kGamma >= 1.0f, "a gamma below 1 could make a crossfade brighter than one ring alone");

Preferences gPrefs;
uint8_t gMode = 0;
bool gRunning = false;
bool gFaultHandled = false;
bool gSerialWasOpen = false;
bool gSavePending = false;
uint32_t gModeStartMs = 0;
uint32_t gLastFrameMs = 0;
uint32_t gLastVbusMs = 0;
uint32_t gMinMv = UINT32_MAX;  // lowest VBUS since the mode started

// B button
bool gButtonRaw = false;
bool gButtonDown = false;
uint32_t gButtonChangedMs = 0;

// Serial input
char gLine[16];
uint8_t gLineLen = 0;
uint32_t gLastCharMs = 0;
constexpr uint32_t kLineIdleMs = 100;  // a command ends at CR or LF, or after this much silence

// ---------------------------------------------------------------- drawing

uint8_t scaled(uint8_t full, float duty) {
  return (uint8_t)(full * duty + 0.5f);  // duty <= 1, so this stays <= 255
}

// LEDs start to start + n - 1 in color c at a duty from 0 to 1. The current scales with the duty.
void fillScaled(uint16_t start, uint16_t n, Rgb c, float duty) {
  if (duty <= 0.0f) return;
  fill_solid(star::leds + start, n, CRGB(scaled(c.r, duty), scaled(c.g, duty), scaled(c.b, duty)));
}

// A level as seen by the eye, from 0 to 1, as a duty up to top.
float dutyFor(float level, float top) {
  return level <= 0.0f ? 0.0f : powf(level, kGamma) * top;
}

void lightRing(uint8_t ring, Rgb c, float duty) {  // ring 1 (outer) to kRings (center)
  fillScaled(led_map::kRingStart[ring - 1], led_map::kRingLen[ring - 1], c, duty);
}

// Rings (inward) and Radiate (outward): each ring crossfades into the next, then a dark pause.
// Slots 1 to kRings are the rings in sweep order; slots 0 and kRings + 1 are the dark ends.
void lightSlot(uint8_t slot, Rgb c, float level, bool outward) {
  if (slot < 1 || slot > kRings) return;
  lightRing(outward ? kRings + 1 - slot : slot, c, dutyFor(level, 1.0f));
}

void drawSweep(uint32_t t, Rgb c, uint32_t fadeMs, bool outward) {
  t %= (kRings + 1) * fadeMs + kSweepPauseMs;
  const uint32_t i = t / fadeMs;  // fade i hands over from slot i to slot i + 1
  if (i > kRings) return;         // the dark pause
  const float x = (float)(t % fadeMs) / fadeMs;
  lightSlot((uint8_t)i, c, 1.0f - x, outward);
  lightSlot((uint8_t)(i + 1), c, x, outward);
}

// Breathe: the whole star rises and falls smoothly between kBreatheLow and the top.
void drawBreathe(uint32_t t, Rgb c, uint32_t periodMs) {
  const float wave = 0.5f - 0.5f * cosf((float)TWO_PI * (t % periodMs) / periodMs);  // 0 -> 1 -> 0
  const float level = kBreatheLow + (1.0f - kBreatheLow) * wave;
  fillScaled(0, star::kLedCount, c, dutyFor(level, kWholeStarPct / 100.0f));
}

// Fill: the rings light one by one from the center out and stay on. The full star holds,
// fades out together, stays dark for a moment, then it starts again.
void drawFill(uint32_t t, Rgb c, uint32_t fadeMs) {
  const uint32_t buildMs = kRings * fadeMs;
  t %= buildMs + kFillHoldMs + kFillFadeOutMs + kFillDarkMs;
  float out = 1.0f;  // the whole star's fade-out
  if (t >= buildMs + kFillHoldMs) {
    const uint32_t u = t - buildMs - kFillHoldMs;
    if (u >= kFillFadeOutMs) return;  // dark
    out = 1.0f - (float)u / kFillFadeOutMs;
  }
  for (uint8_t k = 0; k < kRings && t >= k * fadeMs; k++) {  // k = 0 is the center ring
    const uint32_t since = t - k * fadeMs;
    const float level = since >= fadeMs ? 1.0f : (float)since / fadeMs;
    lightRing(kRings - k, c, dutyFor(level * out, kWholeStarPct / 100.0f));
  }
}

// Fill leds[] for mode m at time t (ms) since the mode started.
void drawMode(const Mode& m, uint32_t t) {
  fill_solid(star::leds, star::kLedCount, CRGB::Black);
  switch (m.effect) {
    case Effect::Rings: drawSweep(t, m.color, m.timeMs, false); break;
    case Effect::Radiate: drawSweep(t, m.color, m.timeMs, true); break;
    case Effect::Breathe: drawBreathe(t, m.color, m.timeMs); break;
    case Effect::Glow: fillScaled(0, star::kLedCount, m.color, kWholeStarPct / 100.0f); break;
    case Effect::Fill: drawFill(t, m.color, m.timeMs); break;
  }
}

// ---------------------------------------------------------------- modes and power

float volts(uint32_t mv) {
  return mv / 1000.0f;
}

const char* faultText() {
  return star::faultPinHigh() ? "HIGH" : "LOW";
}

void printBanner() {
  Serial.println();
  Serial.println("=== Christmas Star modes ===");
  Serial.printf("Built %s %s. FastLED %d.%d.%d, color order %s.\n", __DATE__, __TIME__, FASTLED_VERSION / 1000000,
                (FASTLED_VERSION / 1000) % 1000, FASTLED_VERSION % 1000, star::colorOrderName());
  Serial.println("Modes (press B on the XIAO for the next one, or type m <number>):");
  for (uint8_t i = 0; i < kModeCount; i++) {
    Serial.printf("%s %u  %s\n", i == gMode ? ">" : " ", i + 1, kModes[i].name);
  }
  const char* state = star::faultLatched() ? "FAULT LATCHED, LED power off until a reboot"
                      : gRunning           ? "running"
                                           : "stopped (type go to start again)";
  Serial.printf("State: %s | LED_FAULT %s | VBUS %.2f V", state, faultText(), volts(star::readVbusMv()));
  if (gMinMv != UINT32_MAX) Serial.printf(", lowest %.2f V in this mode", volts(gMinMv));
  Serial.println();
  Serial.println("Commands: m <number> mode | x off | go start again | ? this text");
}

void selectMode(uint8_t mode) {
  gMode = mode;
  gModeStartMs = millis();
  gMinMv = UINT32_MAX;
  gSavePending = true;  // written to flash between frames, see loop()
  Serial.printf("Mode %u of %u: %s\n", gMode + 1, kModeCount, kModes[gMode].name);
}

// Writing flash briefly stalls code that runs from flash, which could garble an LED frame
// that is still going out. So loop() only calls this when no frame is in flight.
void saveModeIfPending() {
  if (!gSavePending) return;
  gSavePending = false;
  gPrefs.putUChar("mode", gMode);
}

void startAnimation() {
  if (!star::ledPowerOn()) {  // also false at once if a fault is already latched
    Serial.println("LED power stays off because of an LED fault. Check the star isn't backwards (its LEDs");
    Serial.println("must face away from the XIAO), then reboot to clear the fault: RESET or replug USB.");
    return;
  }
  const uint32_t now = millis();
  gRunning = true;
  gModeStartMs = now;
  gLastFrameMs = now - kFrameMs;  // first frame right away
  gLastVbusMs = now - kVbusCheckMs;
  gMinMv = UINT32_MAX;
  Serial.printf("Running mode %u: %s.\n", gMode + 1, kModes[gMode].name);
}

void stopAnimation() {
  star::ledPowerOff();
  gRunning = false;
  Serial.println("Stopped: LEDs blanked, then LED power off. Type go to start again.");
}

// True once per press of the B button, after it has been down for kDebounceMs.
bool buttonPressed(uint32_t now) {
  const bool raw = digitalRead(kPinButton) == LOW;
  if (raw != gButtonRaw) {
    gButtonRaw = raw;
    gButtonChangedMs = now;
  }
  if (raw == gButtonDown || now - gButtonChangedMs < kDebounceMs) return false;
  gButtonDown = raw;
  return raw;
}

// ---------------------------------------------------------------- serial commands

void handleCommand(const char* cmd) {
  Serial.printf("> %s\n", cmd);
  if (strcmp(cmd, "x") == 0) {
    stopAnimation();
  } else if (strcmp(cmd, "go") == 0) {
    if (gRunning) {
      Serial.println("Already running.");
    } else {
      startAnimation();
    }
  } else if (strcmp(cmd, "?") == 0) {
    printBanner();
  } else if (cmd[0] == 'm') {
    char* end = nullptr;
    const long n = strtol(cmd + 1, &end, 10);
    if (end == cmd + 1 || *end != '\0' || n < 1 || n > kModeCount) {
      Serial.printf("Usage: m <number>, with a number from 1 to %u.\n", kModeCount);
    } else {
      selectMode(n - 1);
    }
  } else {
    Serial.printf("Unknown command '%s'. Commands: m <number> | x | go | ?\n", cmd);
  }
}

// Copy the finished line, trimmed and lowercased. Returns false for a blank line.
bool takeLine(char* out, size_t outSize) {
  gLine[gLineLen] = '\0';
  gLineLen = 0;
  const char* s = gLine;
  while (*s == ' ' || *s == '\t') s++;
  size_t n = strlen(s);
  while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) n--;
  if (n >= outSize) n = outSize - 1;
  for (size_t i = 0; i < n; i++) out[i] = (char)tolower((unsigned char)s[i]);
  out[n] = '\0';
  return n > 0;
}

// A command ends at CR or LF, or after kLineIdleMs of silence. Blank lines are ignored.
bool readCommand(char* out, size_t outSize) {
  while (Serial.available() > 0) {
    const int c = Serial.read();
    if (c == '\r' || c == '\n') {
      if (gLineLen > 0 && takeLine(out, outSize)) return true;
      continue;
    }
    if (gLineLen < sizeof(gLine) - 1) gLine[gLineLen++] = (char)c;
    gLastCharMs = millis();
  }
  if (gLineLen > 0 && millis() - gLastCharMs >= kLineIdleMs) return takeLine(out, outSize);
  return false;
}

// ---------------------------------------------------------------- setup and loop

void setup() {
  star::begin();                      // LED_EN LOW and LED_DATA LOW before anything else
  pinMode(kPinButton, INPUT_PULLUP);  // B button
  gPrefs.begin("star", false);
  gMode = gPrefs.getUChar("mode", 0);
  if (gMode >= kModeCount) gMode = 0;  // saved from a longer mode list
  // With the default USB mode (TinyUSB), serial output is dropped at once while no Serial
  // Monitor has the port open. The settings print when a Serial Monitor opens.
  Serial.begin(115200);
  startAnimation();
}

void loop() {
  star::serviceFault();
  if (star::faultLatched() && !gFaultHandled) {
    gFaultHandled = true;
    gRunning = false;
    digitalWrite(star::kPinUserLed, LOW);  // user LED on (active low): shows the fault without a PC
    Serial.println("Stopped by the fault. The XIAO's user LED stays on until a reboot (RESET or replug USB).");
  }

  const bool serialOpen = (bool)Serial;
  if (serialOpen && !gSerialWasOpen) printBanner();
  gSerialWasOpen = serialOpen;

  char cmd[16];
  if (readCommand(cmd, sizeof(cmd))) handleCommand(cmd);

  const uint32_t now = millis();
  if (buttonPressed(now)) selectMode((gMode + 1) % kModeCount);

  if (gRunning && now - gLastVbusMs >= kVbusCheckMs) {
    gLastVbusMs = now;
    const uint32_t mv = star::readVbusMv();
    if (mv < gMinMv) gMinMv = mv;
  }

  if (!gRunning) {
    saveModeIfPending();  // no LED data is going out
  } else if (now - gLastFrameMs >= kFrameMs) {
    saveModeIfPending();  // the last frame finished long ago: a frame takes about 5 ms
    gLastFrameMs = millis();
    drawMode(kModes[gMode], gLastFrameMs - gModeStartMs);
    star::sendFrame();  // sends nothing if LED power is off or a fault is latched
  }
}
