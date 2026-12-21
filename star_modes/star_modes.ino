// star_modes.ino: Christmas Star with a list of modes (Rings, Breathe, Glow, Radiate, Fill, Snow).
// The B (BOOT) button on the XIAO steps through the mode list below. The current mode is
// saved in flash and comes back after unplugging. All LED output goes through star_hw, which
// enforces the firmware rules in CLAUDE.md. After an LED fault, LED power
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

enum class Effect : uint8_t { Rings, Radiate, Breathe, Glow, Fill, Snow };

struct Mode {
  Effect effect;
  Rgb color;
  uint32_t timeMs;  // Rings, Radiate and Fill: per ring. Breathe: per breath. Snow: between new
                    // flakes. Glow: not used.
  const char* name;
};

// ---- Colors (approved December 7, 2026) ----
constexpr Rgb kGold = {184, 134, 11};    // the printed gold, #B8860B
constexpr Rgb kWhite = {110, 110, 110};  // about the same current as the gold

// ---- Mode list: the B button steps through it in order ----
constexpr Mode kModes[] = {
    {Effect::Fill, kGold, 2000, "Fill, gold"},
    {Effect::Radiate, kGold, 2000, "Radiate, gold"},
    {Effect::Rings, kGold, 2000, "Rings, gold"},
    {Effect::Breathe, kGold, 6000, "Breathe, gold"},
    {Effect::Glow, kGold, 0, "Glow, gold"},
    {Effect::Glow, kWhite, 0, "Glow, white"},
    {Effect::Snow, kWhite, 900, "Snow, white"},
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

// ---- Snow (December 20, 2026) ----
// Flakes fall from above the star with a gentle sway. Flakes that reach the bottom point settle
// there, filling it row by row from its tip. The full pile holds, melts away, and it starts over.
constexpr float kFlakeMinMmS = 12.0f;    // fall speed, picked at random for each flake
constexpr float kFlakeMaxMmS = 18.0f;
constexpr float kFlakeSizeMm = 4.5f;     // a soft spot about one LED spacing wide
constexpr float kFlakeSwayMm = 4.0f;     // side to side,
constexpr uint32_t kFlakeSwayMs = 3000;  // once every this long
constexpr uint32_t kPileHoldMs = 5000;   // the full pile holds this long,
constexpr uint32_t kPileMeltMs = 5000;   // then melts away over this long
constexpr uint8_t kMaxFlakes = 16;       // room for every flake in the air: about 13 at once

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
    // Snow's brightest frame depends on where its random flakes fall: the full pile plus the
    // flakes peaked at about 0.6 A in a 10-minute simulation. star::sendFrame() caps it anyway.
    if (m.effect == Effect::Snow) continue;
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

// Snow. Unlike the other effects it keeps state: the flakes in the air and the pile.
constexpr uint8_t countPileLeds() {
  uint8_t n = 0;
  for (const led_map::Led& l : led_map::kLeds) n += l.point == led_map::kBottom;
  return n;
}
constexpr uint8_t kPileLeds = countPileLeds();  // the bottom point's LEDs

struct Flake {
  uint32_t t0;  // when it appeared, ms since the mode started
  float x0, mmPerS, phase;
};
Flake gFlakes[kMaxFlakes];
uint8_t gFlakeCount = 0;
uint32_t gNextFlakeMs = 0;
float gFlakeTopMm, gFlakeBottomMm, gFlakeHalfWidthMm;  // set by setupSnow()
uint8_t gPile[kPileLeds];  // LED indexes of the bottom point, lowest first
bool gSettled[kPileLeds];
uint8_t gSettledCount = 0;
uint32_t gPileFullMs = 0;

// From the LED map: where flakes appear and vanish, and the bottom point's LEDs, lowest first.
void setupSnow() {
  float top = -1e9f, bottom = 1e9f, halfWidth = 0.0f;
  uint8_t n = 0;
  for (uint8_t i = 0; i < star::kLedCount; i++) {
    const led_map::Led& l = led_map::kLeds[i];
    top = fmaxf(top, l.y_mm);
    bottom = fminf(bottom, l.y_mm);
    halfWidth = fmaxf(halfWidth, fabsf(l.x_mm));
    if (l.point != led_map::kBottom) continue;
    uint8_t k = n++;  // insertion sort by height
    while (k > 0 && led_map::kLeds[gPile[k - 1]].y_mm > l.y_mm) {
      gPile[k] = gPile[k - 1];
      k--;
    }
    gPile[k] = i;
  }
  gFlakeTopMm = top + 3 * kFlakeSizeMm;  // out of sight: a flake's glow reaches about 3 sizes
  gFlakeBottomMm = bottom - 3 * kFlakeSizeMm;
  gFlakeHalfWidthMm = halfWidth;
}

void clearPile() {
  for (bool& s : gSettled) s = false;
  gSettledCount = 0;
}

void resetSnow() {
  gFlakeCount = 0;
  gNextFlakeMs = 0;
  clearPile();
}

float randomBetween(float lo, float hi) {
  return lo + (hi - lo) * random(0, 10001) / 10000.0f;
}

// A flake that reaches the lowest row of the pile that isn't full settles in that row, in the
// empty LED nearest to it. A row is the pile LEDs at one height; rows are 7 mm apart.
bool settleOnPile(float fx, float fy, uint32_t t) {
  uint8_t first = 0;
  while (gSettled[first]) first++;  // the pile isn't full, so this stops inside it
  const float rowY = led_map::kLeds[gPile[first]].y_mm;
  if (fy > rowY) return false;
  float halfWidth = 0.0f, nearest = 1e9f;
  uint8_t pick = first;
  for (uint8_t k = 0; k < kPileLeds; k++) {
    const led_map::Led& l = led_map::kLeds[gPile[k]];
    if (fabsf(l.y_mm - rowY) > 0.5f) continue;
    halfWidth = fmaxf(halfWidth, fabsf(l.x_mm));
    if (!gSettled[k] && fabsf(l.x_mm - fx) < nearest) {
      nearest = fabsf(l.x_mm - fx);
      pick = k;
    }
  }
  if (fabsf(fx) > halfWidth + kFlakeSizeMm) return false;  // falls past the side of the point
  gSettled[pick] = true;
  if (++gSettledCount == kPileLeds) gPileFullMs = t;
  return true;
}

void drawSnow(uint32_t t, Rgb c, uint32_t newFlakeMs) {
  for (; t >= gNextFlakeMs; gNextFlakeMs += newFlakeMs) {
    if (gFlakeCount == kMaxFlakes) continue;
    gFlakes[gFlakeCount++] = {gNextFlakeMs, randomBetween(-gFlakeHalfWidthMm, gFlakeHalfWidthMm),
                              randomBetween(kFlakeMinMmS, kFlakeMaxMmS), randomBetween(0.0f, (float)TWO_PI)};
  }
  float pile = 1.0f;  // the pile's level as seen by the eye; it drops to 0 while melting
  if (gSettledCount == kPileLeds) {
    const uint32_t since = t - gPileFullMs;
    if (since >= kPileHoldMs + kPileMeltMs) {
      clearPile();
    } else if (since > kPileHoldMs) {
      pile = 1.0f - (float)(since - kPileHoldMs) / kPileMeltMs;
    }
  }
  float level[star::kLedCount] = {};
  uint8_t kept = 0;
  for (uint8_t f = 0; f < gFlakeCount; f++) {
    const Flake fl = gFlakes[f];
    const uint32_t age = t - fl.t0;
    const float fy = gFlakeTopMm - fl.mmPerS * age / 1000.0f;
    const float fx = fl.x0 + kFlakeSwayMm * sinf((float)TWO_PI * age / kFlakeSwayMs + fl.phase);
    if (fy < gFlakeBottomMm) continue;                                  // fell past the star
    if (gSettledCount < kPileLeds && settleOnPile(fx, fy, t)) continue;  // became part of the pile
    gFlakes[kept++] = fl;
    for (uint8_t i = 0; i < star::kLedCount; i++) {
      const float dx = led_map::kLeds[i].x_mm - fx, dy = led_map::kLeds[i].y_mm - fy;
      const float d2 = dx * dx + dy * dy;
      if (d2 < 9 * kFlakeSizeMm * kFlakeSizeMm) {
        level[i] = fmaxf(level[i], expf(-d2 / (2 * kFlakeSizeMm * kFlakeSizeMm)));
      }
    }
  }
  gFlakeCount = kept;
  for (uint8_t k = 0; k < kPileLeds; k++) {
    if (gSettled[k]) level[gPile[k]] = fmaxf(level[gPile[k]], pile);
  }
  for (uint8_t i = 0; i < star::kLedCount; i++) fillScaled(i, 1, c, dutyFor(level[i], 1.0f));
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
    case Effect::Snow: drawSnow(t, m.color, m.timeMs); break;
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
  resetSnow();  // Snow keeps time from the mode's start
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
  resetSnow();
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
  setupSnow();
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
