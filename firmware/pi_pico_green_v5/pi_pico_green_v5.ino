// =====================================================================
//  Plant watering controller - Raspberry Pi Pico (RP2040)
//  v5: safe pump handling, validated settings, guided calibration
//
//  Requires: earlephilhower RP2040 core, Adafruit GFX, Adafruit ST7789,
//            RTClib (DS3231). logo.h from v4 is unchanged.
// =====================================================================

#include <SPI.h>
#include <Wire.h>
#include <stddef.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <RTClib.h>
#include <EEPROM.h>
#include "logo.h"

// ---------- Pins ----------
#define TFT_CS      17
#define TFT_DC      20
#define TFT_RST     16
#define TFT_BLK     22

#define PUMP_EN      2   // pump driver enable (use a MOSFET/driver board for the pump)
#define SWITCH_PIN  21   // action / pump button, active LOW
#define ENC_DT       6
#define ENC_SW      10   // encoder push button, active LOW
#define ENC_CLK     14

#define I2C_SDA     12
#define I2C_SCK     13

// ---------- Limits ----------
const unsigned long MAX_PUMP_MS        = 5UL * 60UL * 1000UL; // absolute cap for any pump run
const int           DAY_ML_MIN         = 10;     // ml/day
const int           DAY_ML_MAX         = 1000;   // ml/day
const int           RATE_MIN           = 10;     // ml/min
const int           RATE_MAX           = 500;    // ml/min
const int           CAL_RUN_MIN        = 10;     // s
const int           CAL_RUN_MAX        = 120;    // s
const int           CAL_RUN_FIXED_SEC  = 60;     // s, calibration run is always 60 s
const int           CAL_MEASURE_MIN    = 5;      // ml
const int           CAL_MEASURE_MAX    = 2000;   // ml
const int           CAL_WARN_PERCENT   = 30;     // warn if new rate differs this much
const unsigned long MENU_TIMEOUT_MS    = 10000UL;
const unsigned long CAL_TIMEOUT_MS     = 120000UL;
const unsigned long DISPLAY_SLEEP_MS   = 20000UL;
const unsigned long BUTTON_DEBOUNCE_MS = 30UL;

// ---------- EEPROM layout ----------
const uint32_t SETTINGS_MAGIC   = 0x504C4E54UL;  // "PLNT"
const uint8_t  SETTINGS_VERSION = 2;
const int      EEPROM_SIZE      = 64;

struct Settings {
  uint32_t magic;
  uint8_t  version;
  uint8_t  waterHoursIndex;
  uint8_t  calRunSec;      // calibration run length in seconds
  uint8_t  calibrated;     // 1 = rate was measured with the calibration wizard
  int16_t  waterPerDay;    // ml/day
  int16_t  waterPerMinute; // ml/min
  uint16_t checksum;       // computed over field values, not raw struct bytes
};

// ---------- Watering schedule ----------
const int allWaterHoursCount[8] = {1, 1, 1, 1, 1, 2, 3, 4};
const int allWaterHours[8][4] = {
  {6, 0, 0, 0},
  {8, 0, 0, 0},
  {10, 0, 0, 0},
  {12, 0, 0, 0},
  {20, 0, 0, 0},
  {10, 16, 0, 0},
  {10, 12, 16, 0},
  {10, 11, 15, 18}
};

// ---------- Hardware objects ----------
Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);
RTC_DS3231 rtc;
bool rtcFound = false;   // DS3231 answered on I2C
bool rtcValid = false;   // found and time is trustworthy (no lost-power flag)

// ---------- Settings (RAM copy) ----------
int  waterPerDay     = 500;
int  waterPerMinute  = 100;
int  waterHoursIndex = 6;
int  calRunSec       = CAL_RUN_FIXED_SEC;
bool calibrated      = false;
bool settingsDirty   = false;

// ---------- UI state ----------
enum Page {
  PAGE_HOME,
  PAGE_WATER_DAY,
  PAGE_SET_HOUR,
  PAGE_SET_MINUTE,
  PAGE_WATER_HOURS,
  PAGE_CALIBRATE,
  PAGE_COUNT
};

enum CalState {
  CAL_IDLE,      // choose run time, press action button to start
  CAL_MEASURE,   // run finished, enter the measured volume
  CAL_RESULT     // show new rate, save or discard
};

Page     currentPage = PAGE_HOME;
CalState calState    = CAL_IDLE;

int           newHour       = 0;
int           newMinute     = 0;
bool          timeChanged   = false;

int           calMeasuredMl = 0;
int           calOldRate    = 0;
int           calNewRate    = 0;
unsigned long calRunMs      = 0;     // real measured run time of the last calibration
bool          pumpAborted   = false;

// ---------- Timing / runtime state ----------
unsigned long lastTickMs        = 0;
unsigned long lastInteractionMs = 0;
bool          displayOff        = false;
bool          pumpRunning       = false;
uint32_t      lastScheduleKey   = 0;   // hour index (unixtime / 3600) of last scheduled watering

// ---------- Input ----------
struct Button {
  int           pin;
  bool          stableDown;
  bool          rawLast;
  unsigned long changedAt;
  bool          pressEvent;   // true for exactly one loop after a debounced press
};

Button encBtn = {ENC_SW,    false, false, 0, false};
Button actBtn = {SWITCH_PIN, false, false, 0, false};

volatile long          encoderCount = 0;
volatile unsigned long lastEncIsrUs = 0;
long                   lastEncoderCount = 0;

// =====================================================================
//  Small helpers
// =====================================================================

int clampInt(int v, int lo, int hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

// Wraps around at the limits (used for the menu values)
int wrapInt(int v, int lo, int hi) {
  if (v < lo) return hi;
  if (v > hi) return lo;
  return v;
}

// Volume delivered after elapsedMs at the current rate
int deliveredMl(unsigned long elapsedMs) {
  return (int)(waterPerMinute * (elapsedMs / 60000.0f) + 0.5f);
}

int percentChange(int oldV, int newV) {
  if (oldV <= 0) return 0;
  return (newV - oldV) * 100 / oldV;
}

String twoDigits(int v) {
  char buf[4];
  sprintf(buf, "%02d", v);
  return String(buf);
}

String timeString(DateTime t) {
  char buf[10];
  sprintf(buf, "%02d:%02d:%02d", t.hour(), t.minute(), t.second());
  return String(buf);
}

// =====================================================================
//  Pump control - the only place that switches the pump on/off
// =====================================================================

void pumpOn() {
  digitalWrite(PUMP_EN, HIGH);
  pumpRunning = true;
}

void pumpOff() {
  digitalWrite(PUMP_EN, LOW);
  pumpRunning = false;
}

// Runs the pump for targetMs (capped at MAX_PUMP_MS). Stops early if a
// button is pressed. Returns the real elapsed time. Sets pumpAborted.
// The caller must have drawn the screen frame before calling this.
unsigned long runPumpTimed(unsigned long targetMs) {
  if (targetMs > MAX_PUMP_MS) targetMs = MAX_PUMP_MS;
  pumpAborted = false;

  pumpOn();
  unsigned long start = millis();

  while (true) {
    unsigned long elapsed = millis() - start;
    if (elapsed >= targetMs) break;

    updateButton(encBtn);
    updateButton(actBtn);
    if (encBtn.pressEvent || actBtn.pressEvent) {
      pumpAborted = true;
      break;
    }

    unsigned long remainingS = (targetMs - elapsed + 999UL) / 1000UL;
    showLine(0, String(remainingS) + " s", 70, 3, ST77XX_WHITE);
    showLine(1, String(deliveredMl(elapsed)) + " ml", 130, 2, ST77XX_CYAN);
    delay(50);
  }

  pumpOff();
  return millis() - start;
}

// =====================================================================
//  Buttons (debounced, edge-detected)
// =====================================================================

void updateButton(Button &b) {
  b.pressEvent = false;
  bool raw = (digitalRead(b.pin) == LOW);

  if (raw != b.rawLast) {
    b.rawLast = raw;
    b.changedAt = millis();
  }
  if (raw != b.stableDown && millis() - b.changedAt >= BUTTON_DEBOUNCE_MS) {
    b.stableDown = raw;
    if (raw) b.pressEvent = true;
  }
}

// =====================================================================
//  Encoder
// =====================================================================

void handleEncoder() {
  unsigned long nowUs = micros();
  if (nowUs - lastEncIsrUs < 2000UL) return;   // ignore contact bounce
  lastEncIsrUs = nowUs;

  if (digitalRead(ENC_DT) == HIGH) encoderCount++;
  else                             encoderCount--;
}

// =====================================================================
//  Display helpers
//  showLine() only redraws a line when its text changed - no flicker.
// =====================================================================

const int LINE_SLOTS = 5;
String lineCache[LINE_SLOTS];

// Home screen water drops: cache key so they only redraw when something changes
String lastDropKey = "";

void invalidateLines() {
  for (int i = 0; i < LINE_SLOTS; i++) lineCache[i] = "";
  lastDropKey = "";
}

void drawCenteredString(const String &text, int y, int textSize, uint16_t color) {
  tft.setTextSize(textSize);
  tft.setTextColor(color, ST77XX_BLACK);
  int16_t x1, y1;
  uint16_t w, h;
  tft.getTextBounds(text, 0, y, &x1, &y1, &w, &h);
  tft.setCursor((240 - w) / 2, y);
  tft.print(text);
}

void showLine(int slot, const String &text, int y, int textSize, uint16_t color) {
  if (lineCache[slot] == text) return;
  lineCache[slot] = text;
  tft.fillRect(0, y - 2, 240, textSize * 8 + 4, ST77XX_BLACK);
  drawCenteredString(text, y, textSize, color);
}

// Clears the screen and draws the page title. Invalidates all lines.
void drawScreenFrame(const String &title) {
  tft.fillScreen(ST77XX_BLACK);
  invalidateLines();
  drawCenteredString(title, 20, 2, ST77XX_GREEN);
}

void showStartupBitmap() {
  tft.fillScreen(ST77XX_BLACK);
  tft.drawBitmap(0, 0, startup_logo_plant, 240, 280, ST77XX_WHITE);
  tft.drawBitmap(0, 0, startup_logo_text,  240, 280, ST77XX_GREEN);
  tft.drawBitmap(0, 0, startup_logo_soil,  240, 280, ST77XX_WHITE);
}

// =====================================================================
//  Settings in EEPROM (write only when something changed)
// =====================================================================

uint32_t mixHash(uint32_t h, uint32_t v) {
  return (h ^ v) * 16777619UL;   // FNV-1a style
}

uint16_t calcChecksum(const Settings &s) {
  uint32_t h = 2166136261UL;
  h = mixHash(h, s.magic);
  h = mixHash(h, s.version);
  h = mixHash(h, s.waterHoursIndex);
  h = mixHash(h, s.calRunSec);
  h = mixHash(h, s.calibrated);
  h = mixHash(h, (uint16_t)s.waterPerDay);
  h = mixHash(h, (uint16_t)s.waterPerMinute);
  return (uint16_t)(h ^ (h >> 16));
}

Settings currentSettings() {
  Settings s;
  s.magic          = SETTINGS_MAGIC;
  s.version        = SETTINGS_VERSION;
  s.waterHoursIndex = (uint8_t)waterHoursIndex;
  s.calRunSec      = (uint8_t)calRunSec;
  s.calibrated     = calibrated ? 1 : 0;
  s.waterPerDay    = (int16_t)waterPerDay;
  s.waterPerMinute = (int16_t)waterPerMinute;
  s.checksum       = calcChecksum(s);
  return s;
}

void applyDefaults() {
  waterPerDay     = 500;
  waterPerMinute  = 100;
  waterHoursIndex = 6;
  calRunSec       = CAL_RUN_FIXED_SEC;
  calibrated      = false;
}

void loadSettings() {
  Settings s;
  EEPROM.get(0, s);

  bool ok = s.magic == SETTINGS_MAGIC &&
            s.version == SETTINGS_VERSION &&
            s.checksum == calcChecksum(s) &&
            s.waterPerDay >= DAY_ML_MIN && s.waterPerDay <= DAY_ML_MAX &&
            s.waterPerMinute >= RATE_MIN && s.waterPerMinute <= RATE_MAX &&
            s.waterHoursIndex < 8 &&
            s.calRunSec >= CAL_RUN_MIN && s.calRunSec <= CAL_RUN_MAX;

  if (!ok) {
    applyDefaults();
    settingsDirty = true;
    saveSettingsIfDirty();
    return;
  }

  waterPerDay     = s.waterPerDay;
  waterPerMinute  = s.waterPerMinute;
  waterHoursIndex = s.waterHoursIndex;
  calRunSec       = s.calRunSec;
  calibrated      = (s.calibrated == 1);
}

void saveSettingsIfDirty() {
  if (!settingsDirty) return;
  Settings s = currentSettings();
  EEPROM.put(0, s);
  EEPROM.commit();
  settingsDirty = false;
}

// =====================================================================
//  Page rendering
// =====================================================================

String hoursText() {
  String s;
  int count = allWaterHoursCount[waterHoursIndex];
  for (int i = 0; i < count; i++) {
    if (i > 0) s += "/";
    s += String(allWaterHours[waterHoursIndex][i]);
  }
  return s;
}

const char* pageTitle() {
  switch (currentPage) {
    case PAGE_HOME:        return "HOME";
    case PAGE_WATER_DAY:   return "WATER PER DAY";
    case PAGE_SET_HOUR:    return "SET HOUR";
    case PAGE_SET_MINUTE:  return "SET MINUTE";
    case PAGE_WATER_HOURS: return "SET WATER HOURS";
    case PAGE_CALIBRATE:
      if (calState == CAL_MEASURE) return "MEASURE VOLUME";
      if (calState == CAL_RESULT)  return "CALIBRATION";
      return "CALIBRATE PUMP";
    default:               return "";
  }
}

// One drop per watering session of today on the home screen.
// Blue = session hour already reached (watered), gray = still to come.
// Sessions fire at minute 0, so hour <= current hour means done today.
const int DROP_R       = 7;
const int DROP_Y       = 225;   // vertical center of the drop circle
const int DROP_SPACING = 32;

void drawWaterDrop(int cx, int cy, uint16_t color) {
  tft.fillTriangle(cx, cy - 2 * DROP_R, cx - DROP_R, cy, cx + DROP_R, cy, color);
  tft.fillCircle(cx, cy, DROP_R, color);
}

void renderWaterDrops() {
  DateTime now = rtc.now();
  int count = allWaterHoursCount[waterHoursIndex];

  String key;
  for (int i = 0; i < count; i++) {
    int h = allWaterHours[waterHoursIndex][i];
    key += String(h);
    key += (h <= now.hour()) ? "B" : "G";
  }
  if (key == lastDropKey) return;
  lastDropKey = key;

  tft.fillRect(0, DROP_Y - 2 * DROP_R - 2, 240, 4 * DROP_R + 6, ST77XX_BLACK);
  int startX = 120 - (count - 1) * DROP_SPACING / 2;
  for (int i = 0; i < count; i++) {
    bool past = allWaterHours[waterHoursIndex][i] <= now.hour();
    uint16_t color = past ? tft.color565(0, 120, 255) : tft.color565(110, 110, 110);
    drawWaterDrop(startX + i * DROP_SPACING, DROP_Y, color);
  }
}

void renderHome() {
  String t = rtcValid ? timeString(rtc.now()) : String("--:--:--");
  showLine(0, t, 70, 3, ST77XX_WHITE);
  showLine(1, String(waterPerDay) + " ml/day", 130, 2, ST77XX_CYAN);

  if (!rtcValid) {
    showLine(2, "RTC: time not set", 175, 1, ST77XX_RED);
    showLine(3, "Open SET HOUR to fix", 190, 1, ST77XX_RED);
  } else {
    renderWaterDrops();
  }
}

void renderWaterDay() {
  showLine(0, String(waterPerDay) + " ml", 80, 3, ST77XX_WHITE);
}

void renderSetHour() {
  showLine(0, twoDigits(newHour), 80, 3, ST77XX_WHITE);
}

void renderSetMinute() {
  showLine(0, twoDigits(newMinute), 80, 3, ST77XX_WHITE);
}

void renderWaterHours() {
  showLine(0, hoursText(), 80, 2, ST77XX_WHITE);
}

String signedPercent(int oldV, int newV) {
  int pct = percentChange(oldV, newV);
  String s = (pct > 0) ? "+" : "";
  s += String(pct);
  s += "%";
  return s;
}

void renderCalibrate() {
  switch (calState) {
    case CAL_IDLE:
      showLine(0, "Press pump button to", 80, 2, ST77XX_YELLOW);
      showLine(1, "dispense 60 s, then", 108, 2, ST77XX_YELLOW);
      showLine(2, "measure water and", 136, 2, ST77XX_YELLOW);
      showLine(3, "alter flow rate.", 164, 2, ST77XX_YELLOW);
      showLine(4, "push: exit", 200, 2, ST77XX_YELLOW);
      break;

    case CAL_MEASURE:
      showLine(0, String(calMeasuredMl) + " ml", 70, 3, ST77XX_WHITE);
      showLine(1, "Measure with scale", 110, 2, ST77XX_YELLOW);
      showLine(2, "turn: +/-5", 135, 2, ST77XX_YELLOW);
      showLine(3, "push: confirm", 160, 2, ST77XX_YELLOW);
      showLine(4, "pump btn: cancel", 185, 2, ST77XX_YELLOW);
      break;

    case CAL_RESULT:
      showLine(0, "New: " + String(calNewRate) + " ml/min", 60, 2, ST77XX_GREEN);
      showLine(1, "", 100, 1, ST77XX_BLACK);
      if (abs(percentChange(calOldRate, calNewRate)) > CAL_WARN_PERCENT) {
        showLine(2, "Large change: check hose/pump", 125, 1, ST77XX_RED);
      } else {
        showLine(2, "", 125, 1, ST77XX_BLACK);
      }
      showLine(3, "push: save", 150, 2, ST77XX_YELLOW);
      showLine(4, "pump btn: discard", 175, 2, ST77XX_YELLOW);
      break;
  }
}

// Redraws the current page. full = true clears the screen and title first.
void renderPage(bool full) {
  if (full) drawScreenFrame(pageTitle());

  switch (currentPage) {
    case PAGE_HOME:        renderHome();       break;
    case PAGE_WATER_DAY:   renderWaterDay();   break;
    case PAGE_SET_HOUR:    renderSetHour();    break;
    case PAGE_SET_MINUTE:  renderSetMinute();  break;
    case PAGE_WATER_HOURS: renderWaterHours(); break;
    case PAGE_CALIBRATE:   renderCalibrate();  break;
    default: break;
  }
}

// =====================================================================
//  Page navigation
// =====================================================================

void enterPage() {
  // Load the current RTC time when entering a time page
  if ((currentPage == PAGE_SET_HOUR || currentPage == PAGE_SET_MINUTE) && !timeChanged && rtcFound) {
    DateTime now = rtc.now();
    newHour   = now.hour();
    newMinute = now.minute();
  }
  if (currentPage == PAGE_CALIBRATE) calState = CAL_IDLE;
  renderPage(true);
}

// Called whenever the user leaves a page (push, or timeout).
void leavePage() {
  if ((currentPage == PAGE_SET_HOUR || currentPage == PAGE_SET_MINUTE) && timeChanged) {
    if (rtcFound) {
      DateTime now = rtc.now();
      rtc.adjust(DateTime(now.year(), now.month(), now.day(), newHour, newMinute, 0));
      rtcValid = true;
    }
    timeChanged = false;
  }
  if (currentPage == PAGE_CALIBRATE) calState = CAL_IDLE;
  saveSettingsIfDirty();
}

// =====================================================================
//  Calibration wizard
//
//  1. IDLE:    turn to set run time (10-120 s), press pump button to start
//  2. running: pump runs for the set time, press any button to abort
//  3. MEASURE: user measures the real volume in a beaker and enters it
//  4. RESULT:  shows the new rate; push saves it, pump button discards it
//
//  new rate [ml/min] = measured volume [ml] * 60000 / real run time [ms]
// =====================================================================

void calibrationRotate(int dir) {
  if (calState == CAL_MEASURE) {
    calMeasuredMl = clampInt(calMeasuredMl + 5 * dir, CAL_MEASURE_MIN, CAL_MEASURE_MAX);
  }
}

void calibrationRun() {
  drawScreenFrame("CALIBRATING");

  unsigned long target = CAL_RUN_FIXED_SEC * 1000UL;   // fixed 60 s run
  unsigned long elapsed = runPumpTimed(target);

  if (pumpAborted || elapsed < 1000UL) {
    calState = CAL_IDLE;
    renderPage(true);
    return;
  }

  calRunMs = elapsed;
  calOldRate = waterPerMinute;

  // Suggest the value the current rate would give, so the user only corrects it
  calMeasuredMl = clampInt((int)(waterPerMinute * (elapsed / 60000.0f) + 0.5f),
                           CAL_MEASURE_MIN, CAL_MEASURE_MAX);
  calState = CAL_MEASURE;
  renderPage(true);
}

void calibrationFinishMeasure() {
  float rate = calMeasuredMl * 60000.0f / (float)calRunMs;
  calNewRate = clampInt((int)(rate + 0.5f), RATE_MIN, RATE_MAX);
  calState = CAL_RESULT;
  renderPage(true);
}

void calibrationSave() {
  waterPerMinute = calNewRate;
  calibrated     = true;
  settingsDirty  = true;
  saveSettingsIfDirty();
  calState = CAL_IDLE;
  renderPage(true);
}

void calibrationDiscard() {
  calState = CAL_IDLE;
  renderPage(true);
}

// =====================================================================
//  Watering
// =====================================================================

// Manual watering: runs while the pump button is held (max MAX_PUMP_MS)
void runManualWatering() {
  drawScreenFrame("WATER FLOWS");
  pumpOn();
  unsigned long start = millis();

  while (actBtn.stableDown && millis() - start < MAX_PUMP_MS) {
    updateButton(actBtn);
    showLine(0, String(deliveredMl(millis() - start)) + " ml", 80, 3, ST77XX_WHITE);
    delay(50);
  }

  pumpOff();
  renderPage(true);
}

// Scheduled watering: daily volume split across the sessions of this hour
void waterScheduled() {
  int sessions = allWaterHoursCount[waterHoursIndex];
  float amountMl = (float)waterPerDay / sessions;
  unsigned long ms = (unsigned long)(amountMl * 60000.0f / waterPerMinute);

  drawScreenFrame("WATERING");
  runPumpTimed(ms);
  renderPage(true);
}

void checkSchedule() {
  if (!rtcValid) return;   // never water with an unknown time

  DateTime now = rtc.now();
  if (now.minute() != 0) return;

  // One key per hour: the watering can only fire once per scheduled hour
  uint32_t key = now.unixtime() / 3600UL;
  if (key == lastScheduleKey) return;

  int count = allWaterHoursCount[waterHoursIndex];
  for (int i = 0; i < count; i++) {
    if (allWaterHours[waterHoursIndex][i] == now.hour()) {
      lastScheduleKey = key;
      waterScheduled();
      return;
    }
  }
}

// =====================================================================
//  Input handlers
// =====================================================================

void onRotate(int dir) {
  switch (currentPage) {
    case PAGE_WATER_DAY:
      waterPerDay = wrapInt(waterPerDay + 10 * dir, DAY_ML_MIN, DAY_ML_MAX);
      settingsDirty = true;
      break;
    case PAGE_SET_HOUR:
      newHour = wrapInt(newHour + dir, 0, 23);
      timeChanged = true;
      break;
    case PAGE_SET_MINUTE:
      newMinute = wrapInt(newMinute + dir, 0, 59);
      timeChanged = true;
      break;
    case PAGE_WATER_HOURS:
      waterHoursIndex = wrapInt(waterHoursIndex + dir, 0, 7);
      settingsDirty = true;
      break;
    case PAGE_CALIBRATE:
      calibrationRotate(dir);
      break;
    default:
      break;
  }
  renderPage(false);
}

void onEncoderPush() {
  if (currentPage == PAGE_CALIBRATE) {
    if (calState == CAL_MEASURE) { calibrationFinishMeasure(); return; }
    if (calState == CAL_RESULT)  { calibrationSave();          return; }
  }

  // Otherwise: go to the next page (wraps around to HOME)
  leavePage();
  currentPage = (Page)((currentPage + 1) % PAGE_COUNT);
  enterPage();
}

void onActionPress() {
  if (currentPage == PAGE_CALIBRATE) {
    switch (calState) {
      case CAL_IDLE:    calibrationRun();     return;
      case CAL_MEASURE: calibrationDiscard(); return;   // cancel
      case CAL_RESULT:  calibrationDiscard(); return;   // discard
    }
  }
  runManualWatering();
}

void wakeDisplay() {
  lastInteractionMs = millis();
  if (displayOff) {
    displayOff = false;
    digitalWrite(TFT_BLK, HIGH);
    renderPage(true);
  }
}

// =====================================================================
//  Periodic tick (1 s): timeouts, display sleep, schedule, redraw
// =====================================================================

void onTick() {
  unsigned long idle = millis() - lastInteractionMs;

  if (currentPage != PAGE_HOME) {
    unsigned long limit = (currentPage == PAGE_CALIBRATE) ? CAL_TIMEOUT_MS : MENU_TIMEOUT_MS;
    if (idle > limit) {
      leavePage();
      currentPage = PAGE_HOME;
      renderPage(true);
    } else {
      renderPage(false);
    }
  } else {
    if (!displayOff && idle > DISPLAY_SLEEP_MS) {
      displayOff = true;
      tft.fillScreen(ST77XX_BLACK);
      digitalWrite(TFT_BLK, LOW);
    } else if (!displayOff) {
      renderPage(false);
    }
  }

  checkSchedule();
}

// =====================================================================
//  Arduino entry points
// =====================================================================

void setup() {
  pinMode(TFT_BLK, OUTPUT);
  digitalWrite(TFT_BLK, LOW);

  pinMode(PUMP_EN, OUTPUT);
  digitalWrite(PUMP_EN, LOW);     // pump off before anything else happens

  pinMode(SWITCH_PIN, INPUT_PULLUP);
  pinMode(ENC_DT,     INPUT_PULLUP);
  pinMode(ENC_CLK,    INPUT_PULLUP);
  pinMode(ENC_SW,     INPUT_PULLUP);

  Serial.begin(9600);

  EEPROM.begin(EEPROM_SIZE);
  loadSettings();

  Wire.setSDA(I2C_SDA);
  Wire.setSCL(I2C_SCK);
  Wire.begin();
  rtcFound = rtc.begin();
  rtcValid = rtcFound && !rtc.lostPower();
  if (!rtcFound) Serial.println("DS3231 not found");

  attachInterrupt(digitalPinToInterrupt(ENC_CLK), handleEncoder, RISING);

  tft.init(240, 280);
  tft.setRotation(2);
  showStartupBitmap();
  digitalWrite(TFT_BLK, HIGH);
  delay(2000);

  lastInteractionMs = millis();
  lastTickMs        = millis();
  renderPage(true);
}

void loop() {
  updateButton(encBtn);
  updateButton(actBtn);

  // Encoder steps
  noInterrupts();
  long count = encoderCount;
  interrupts();

  long steps = count - lastEncoderCount;
  if (steps != 0) {
    lastEncoderCount = count;
    wakeDisplay();
    int dir = (steps > 0) ? 1 : -1;
    long n = (steps > 0) ? steps : -steps;
    for (long i = 0; i < n; i++) onRotate(dir);
  }

  // Buttons
  if (encBtn.pressEvent) {
    wakeDisplay();
    onEncoderPush();
  }
  if (actBtn.pressEvent) {
    wakeDisplay();
    onActionPress();
  }

  // 1-second tick
  if (millis() - lastTickMs >= 1000UL) {
    lastTickMs = millis();
    onTick();
  }

  delay(5);
}