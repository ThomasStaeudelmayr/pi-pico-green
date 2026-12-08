#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <RTClib.h>
#include <EEPROM.h>
#include "logo.h"

// --- Pin-Definitionen ---
#define TFT_CS      17
#define TFT_DC      20
#define TFT_RST     16
#define TFT_BLK     22   

#define PUMP_EN     2
#define SWITCH_PIN  21   
#define ENC_DT      6    
#define ENC_SW      10   
#define ENC_CLK     14   

#define I2C_SDA     12
#define I2C_SCK     13

Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);
RTC_DS3231 rtc;

// --- Variablen ---
int waterPerDay = 500;
int waterPerMinute = 100;
int menuePointer = 0;
int newHour = 11;
int newMinute = 12;
int returnToHomeCounter = 0;
const int returnToHomeLimit = 10;
int displaySleepCounter = 0;
const int displaySleeplimit = 20;
int waterHoursIndex = 6;
bool busyFlag = false;
bool buttonEnable = true;
bool timeChangedFlag = false;
bool displayIsOff = false;

// Cache-Variablen zur Vermeidung unnötiger Redraws (gegen Flackern)
String lastDrawnTime = "";
int lastDrawnWaterPerDay = -1;
String lastDrawnMenuVal = "";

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

// Struktur für EEPROM-Speicherung
struct Settings {
  int waterPerDay;
  int waterPerMinute;
  int waterHoursIndex;
};

volatile long encoderCount = 0;
long lastEncoderCount = 0;
volatile bool lastEncSwState = HIGH;
unsigned long lastMillis = 0;

void setup() {
  pinMode(TFT_BLK, OUTPUT);
  pinMode(SWITCH_PIN, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  pinMode(PUMP_EN, OUTPUT);
  digitalWrite(PUMP_EN, LOW);
  digitalWrite(TFT_BLK, LOW); // Backlight anfangs aus

  Serial.begin(9600);

  // EEPROM initialisieren (512 Byte sind mehr als genug)
  EEPROM.begin(512);
  readFlash();

  Wire.setSDA(I2C_SDA);
  Wire.setSCL(I2C_SCK);
  Wire.begin();
  if (!rtc.begin()) {
    Serial.println("Couldn't find RTC!");
  }

  attachInterrupt(digitalPinToInterrupt(ENC_CLK), handleEncoder, RISING);

  tft.init(240, 280);
  tft.setRotation(2);
  tft.fillScreen(ST77XX_BLACK);
  
  // Startbildschirm für 2 Sekunden anzeigen
  showStartupBitmap();
  digitalWrite(TFT_BLK, HIGH); // Backlight einschalten
  delay(2000);

  drawStaticUI();
}

void handleEncoder() {
  if (digitalRead(ENC_DT) == HIGH) {
    encoderCount++;
  } else {
    encoderCount--;
  }
}

void loop() {
  noInterrupts();
  long currentEncoderCount = encoderCount;
  interrupts();

  if (currentEncoderCount != lastEncoderCount) {
    int diff = currentEncoderCount - lastEncoderCount;
    lastEncoderCount = currentEncoderCount;
    displaySleepCount("reset");
    returnToHomeTimer("reset");
    
    if (diff > 0) {
      changeValue("increase");
    } else {
      changeValue("decrease");
    }
    updateDynamicUI();
  }

  bool encSwVal = digitalRead(ENC_SW);
  if (lastEncSwState == HIGH && encSwVal == LOW) {
    delay(50); 
    if (digitalRead(ENC_SW) == LOW) {
      displaySleepCount("reset");
      returnToHomeTimer("reset");
      newPage();
      increaseMenuePointer();
      drawStaticUI();
    }
  }
  lastEncSwState = encSwVal;

  if (digitalRead(SWITCH_PIN) == LOW && buttonEnable) {
    displaySleepCount("reset");
    delay(50);
    if (digitalRead(SWITCH_PIN) == LOW) {
      if (menuePointer == 5) {
        waterMinuteCalibration();
        buttonEnable = true;
        returnToHomeTimer("reset");
        drawStaticUI();
      } else {
        waterButtonTrigger();
      }
    }
  }

  if (millis() - lastMillis >= 1000) {
    lastMillis = millis();
    handleTimerTick();
  }
}

// Zentriertes Zeichnen mit Hintergrundfarbe für flickerfreies Überschreiben
void drawCenteredString(String text, int y, int textSize, uint16_t color, uint16_t bgCol) {
  tft.setTextSize(textSize);
  tft.setTextColor(color, bgCol);
  int16_t x1, y1;
  uint16_t w, h;
  tft.getTextBounds(text, 0, y, &x1, &y1, &w, &h);
  int x = (240 - w) / 2;
  tft.setCursor(x, y);
  tft.print(text);
}

void showStartupBitmap() {
  uint16_t customGreen = tft.color565(127, 227, 154);
  tft.fillScreen(ST77XX_BLACK);
  tft.drawBitmap(0, 0, startup_logo_plant, 240, 280, ST77XX_WHITE);
  tft.drawBitmap(0, 0, startup_logo_text, 240, 280, ST77XX_GREEN);
  uint16_t customBrown = tft.color565(139, 69, 19);
  tft.drawBitmap(0, 0, startup_logo_soil, 240, 280, ST77XX_WHITE);
}

void displaySleepCount(String action) {
  if (action == "reset") {
    displaySleepCounter = 0;
    if (displayIsOff) {
      displayIsOff = false;
      digitalWrite(TFT_BLK, HIGH); // Backlight einschalten
      drawStaticUI();
    }
  }
  if (action == "increment") displaySleepCounter++;
}

void returnToHomeTimer(String action) {
  if (action == "reset") returnToHomeCounter = 0;
  if (action == "increment") returnToHomeCounter++;
}

void increaseMenuePointer() {
  menuePointer++;
  if (menuePointer > 5) menuePointer = 0;

  // Aktuelle Zeit laden, wenn man das Stunden-Menü betritt
  if (menuePointer == 2) {
    DateTime now = rtc.now();
    newHour = now.hour();
    newMinute = now.minute();
    timeChangedFlag = false;
  }
}

void changeValue(String action) {
  int sign = (action == "increase") ? 1 : -1;
  
  if (menuePointer == 1) {
    waterPerDay += 10 * sign;
    if (waterPerDay < 0) waterPerDay = 1000;
    else if (waterPerDay > 1000) waterPerDay = 0;
  } else if (menuePointer == 4) {
    waterHoursIndex += 1 * sign;
    if (waterHoursIndex < 0) waterHoursIndex = 7;
    else if (waterHoursIndex > 7) waterHoursIndex = 0;
  } else if (menuePointer == 5) {
    waterPerMinute += 10 * sign;
    if (waterPerMinute < 0) waterPerMinute = 250;
    else if (waterPerMinute > 250) waterPerMinute = 0;
  } else if (menuePointer == 2) {
    newHour += 1 * sign;
    if (newHour < 0) newHour = 23;
    else if (newHour > 23) newHour = 0;
    timeChangedFlag = true;
  } else if (menuePointer == 3) {
    newMinute += 1 * sign;
    if (newMinute < 0) newMinute = 59;
    else if (newMinute > 59) newMinute = 0;
    timeChangedFlag = true;
  }
}

void newPage() {
  // Zeit speichern beim Verlassen der Stunden- oder Minuten-Seite
  if ((menuePointer == 2 || menuePointer == 3) && timeChangedFlag) {
    DateTime now = rtc.now();
    rtc.adjust(DateTime(now.year(), now.month(), now.day(), newHour, newMinute, 0));
    timeChangedFlag = false;
  }

  if (menuePointer == 5) {
    storeFlash();
  }
}

void drawStaticUI() {
  tft.fillScreen(ST77XX_BLACK);
  
  // Caches beim Seitenwechsel zurücksetzen
  lastDrawnTime = "";
  lastDrawnWaterPerDay = -1;
  lastDrawnMenuVal = "";

  String heading = "";
  if (menuePointer == 0) heading = "HOME";
  else if (menuePointer == 1) heading = "WATER PER DAY";
  else if (menuePointer == 2) heading = "SET HOUR";
  else if (menuePointer == 3) heading = "SET MINUTE";
  else if (menuePointer == 4) heading = "SET WATER HOURS";
  else if (menuePointer == 5) heading = "WATER PER MINUTE";

  drawCenteredString(heading, 20, 2, ST77XX_GREEN, ST77XX_BLACK);
  updateDynamicUI();
}

void updateDynamicUI() {
  DateTime now = rtc.now();

  if (menuePointer == 0) {
    char timeBuf[10];
    sprintf(timeBuf, "%02d:%02d:%02d", now.hour(), now.minute(), now.second());
    String currentTime = String(timeBuf);

    if (currentTime != lastDrawnTime) {
      lastDrawnTime = currentTime;
      drawCenteredString(currentTime, 70, 3, ST77XX_WHITE, ST77XX_BLACK);
    }

    if (waterPerDay != lastDrawnWaterPerDay) {
      lastDrawnWaterPerDay = waterPerDay;
      String valStr = String(waterPerDay) + " ml/day";
      drawCenteredString(valStr, 130, 2, ST77XX_CYAN, ST77XX_BLACK);
    }
  } else {
    String valStr = "";
    String unit = "";

    if (menuePointer == 1) { valStr = String(waterPerDay); unit = " ml"; }
    else if (menuePointer == 2) { valStr = String(newHour); unit = ""; }
    else if (menuePointer == 3) { valStr = String(newMinute); unit = ""; }
    else if (menuePointer == 4) { 
      int count = allWaterHoursCount[waterHoursIndex];
      for(int i = 0; i < count; i++) {
        valStr += String(allWaterHours[waterHoursIndex][i]) + "/";
      }
      if(valStr.length() > 0) valStr.remove(valStr.length() - 1);
      unit = ""; 
    }
    else if (menuePointer == 5) { valStr = String(waterPerMinute); unit = " ml"; }

    String fullValStr = valStr + unit;
    if (fullValStr != lastDrawnMenuVal) {
      lastDrawnMenuVal = fullValStr;
      tft.fillRect(0, 80, 240, 40, ST77XX_BLACK); 
      drawCenteredString(fullValStr, 80, 3, ST77XX_WHITE, ST77XX_BLACK);
    }
  }
}

void handleTimerTick() {
  if (!busyFlag) {
    DateTime now = rtc.now();
    if (menuePointer == 0) {
      if (displaySleepCounter >= displaySleeplimit) {
        if (!displayIsOff) {
          tft.fillScreen(ST77XX_BLACK);
          digitalWrite(TFT_BLK, LOW); // Backlight aus im Sleep
          displayIsOff = true;
        }
      } else {
        updateDynamicUI();
        displaySleepCount("increment");
      }
    } else {
      returnToHomeTimer("increment");
      if (returnToHomeCounter >= returnToHomeLimit) {
        returnToHomeTimer("reset");
        menuePointer = 0;
        drawStaticUI();
        storeFlash();
      }
    }
    checkWaterTime(now);
  }
}

void checkWaterTime(DateTime now) {
  int count = allWaterHoursCount[waterHoursIndex];
  int hourNow = now.hour();
  int minNow = now.minute();
  int secNow = now.second();

  for (int i = 0; i < count; i++) {
    if (allWaterHours[waterHoursIndex][i] == hourNow && minNow == 0 && secNow < 3) {
      waterNow();
      break;
    }
  }
}

void waterNow() {
  buttonEnable = false;
  digitalWrite(PUMP_EN, HIGH);
  busyFlag = true;

  int sessions = allWaterHoursCount[waterHoursIndex];
  float waterAmountNow = (float)waterPerDay / sessions;
  float duration = (waterAmountNow / waterPerMinute) * 60.0;

  tft.fillScreen(ST77XX_BLACK);
  drawCenteredString("WATERING", 20, 2, ST77XX_RED, ST77XX_BLACK);

  int seconds = 0;
  while (seconds < (int)duration) {
    tft.fillRect(0, 70, 240, 80, ST77XX_BLACK);
    
    drawCenteredString(String((int)(round(duration - seconds))) + " s", 70, 3, ST77XX_WHITE, ST77XX_BLACK);
    drawCenteredString(String((int)(round(waterAmountNow))) + " ml", 130, 2, ST77XX_CYAN, ST77XX_BLACK);

    delay(1000);
    seconds++;
  }

  returnToHomeTimer("reset");
  busyFlag = false;
  buttonEnable = true;
  digitalWrite(PUMP_EN, LOW);
  drawStaticUI();
}

void waterMinuteCalibration() {
  busyFlag = true;
  digitalWrite(PUMP_EN, HIGH);
  tft.fillScreen(ST77XX_BLACK);
  
  drawCenteredString("CALIBRATION", 20, 2, ST77XX_YELLOW, ST77XX_BLACK);

  int seconds = 0;
  while (seconds < 60) {
    tft.fillRect(0, 70, 240, 40, ST77XX_BLACK);
    drawCenteredString(String(60 - seconds) + " s", 70, 3, ST77XX_WHITE, ST77XX_BLACK);

    delay(1000);
    seconds++;
  }
  digitalWrite(PUMP_EN, LOW);
  busyFlag = false;
  returnToHomeTimer("reset");
  increaseMenuePointer();
}

void waterButtonTrigger() {
  digitalWrite(PUMP_EN, HIGH);
  tft.fillScreen(ST77XX_BLACK);
  
  drawCenteredString("WATER FLOWS", 20, 2, ST77XX_RED, ST77XX_BLACK);

  float y = 0;
  while (digitalRead(SWITCH_PIN) == LOW) {
    y += 0.2;
    float water = (waterPerMinute / 60.0) * y;
    
    tft.fillRect(0, 80, 240, 40, ST77XX_BLACK);
    drawCenteredString(String((int)round(water)) + " ml", 80, 3, ST77XX_WHITE, ST77XX_BLACK);

    delay(200);
  }
  digitalWrite(PUMP_EN, LOW);
  drawStaticUI();
}

void readFlash() {
  Settings customSettings;
  EEPROM.get(0, customSettings);

  // Fallback-Werte, falls das EEPROM noch unbeschrieben / leer ist
  if (customSettings.waterPerDay <= 0 || customSettings.waterPerDay > 5000 || 
      customSettings.waterPerMinute <= 0 || customSettings.waterPerMinute > 1000 || 
      customSettings.waterHoursIndex < 0 || customSettings.waterHoursIndex > 7) {
    waterPerDay = 500;
    waterPerMinute = 100;
    waterHoursIndex = 6;
    storeFlash();
  } else {
    waterPerDay = customSettings.waterPerDay;
    waterPerMinute = customSettings.waterPerMinute;
    waterHoursIndex = customSettings.waterHoursIndex;
  }
}

void storeFlash() {
  Settings customSettings;
  customSettings.waterPerDay = waterPerDay;
  customSettings.waterPerMinute = waterPerMinute;
  customSettings.waterHoursIndex = waterHoursIndex;

  EEPROM.put(0, customSettings);
  EEPROM.commit();
}