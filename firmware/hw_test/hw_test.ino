#include <Adafruit_GFX.h>    // Core graphics library
#include <Adafruit_ST7789.h> // Hardware-specific library for ST7789
#include <SPI.h>
#include <Wire.h>
#include <RTClib.h>

// --- Pin Definitions based on your layout ---
#define TFT_CS      17
#define TFT_DC      20
#define TFT_RST     16
#define TFT_BLK     22   

#define PUMP_EN     2
#define SWITCH_PIN  21   // SWITH
#define VSENS_PIN   26   // ADC0 (GPIO 26)

#define ENC_DT      6    // Connected to DT
#define ENC_SW      10   // Connected to SW
#define ENC_CLK     14   // Connected to CLK

#define I2C_SDA     12
#define I2C_SCK     13

// Initialize Display and RTC
Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);
RTC_DS3231 rtc;

// Rotary Encoder variables (volatile for interrupts)
volatile long encoderCount = 0;
volatile bool encoderButtonState = false;

// Interrupt Service Routine for Rotary Encoder Rotation
void handleEncoder() {
  static unsigned long lastInterruptTime = 0;
  unsigned long interruptTime = millis();

  // Simple software debounce filter (2ms)
  if (interruptTime - lastInterruptTime > 2) {
    if (digitalRead(ENC_DT) == HIGH) {
      encoderCount++;
    } else {
      encoderCount--;
    }
    lastInterruptTime = interruptTime;
  }
}

void setup() {
  Serial.begin(9600);
  Serial.println("System Hardware Diagnostic Initializing...");

  // 1. Initialize I2C with custom pins for DS3231
  Wire.setSDA(I2C_SDA);
  Wire.setSCL(I2C_SCK);
  Wire.begin();

  // 2. Initialize DS3231 RTC
  if (!rtc.begin()) {
    Serial.println("Couldn't find RTC!");
  }
  if (rtc.lostPower()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  // 3. Initialize GPIO Pins
  pinMode(PUMP_EN, OUTPUT);
  digitalWrite(PUMP_EN, LOW);

  pinMode(SWITCH_PIN, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);

  // Attach Interrupt to CLK pin on Rising Edge
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), handleEncoder, RISING);

  // 4. Initialize Display
  tft.init(240, 280); 
  tft.setRotation(2); 
  tft.fillScreen(0x0000); 

  drawStaticUI();
}

void loop() {
  // Read Switches & Sensors
  bool switchState = digitalRead(SWITCH_PIN) == LOW;     
  bool encButtonState = digitalRead(ENC_SW) == LOW;      

  // Read Vin ADC Sensor
  int rawAdc = analogRead(VSENS_PIN);
  float voltage = (rawAdc * 3.3) / 1023.0; 

  // Toggle Pump output based on switch
  digitalWrite(PUMP_EN, switchState ? HIGH : LOW);

  // Read RTC Time
  DateTime now = rtc.now();

  // Safely copy volatile encoder count
  noInterrupts();
  long currentCount = encoderCount;
  interrupts();

  // --- Update Display Dashboard ---
  updateDisplay(now, currentCount, switchState, encButtonState, voltage, switchState);

  delay(100); 
}

void drawStaticUI() {
  tft.fillScreen(0x0000);
  
  tft.setCursor(15, 10);
  tft.setTextColor(ST77XX_GREEN);
  tft.setTextSize(2);
  tft.println("HARDWARE TESTER");

  tft.drawFastHLine(10, 35, 220, ST77XX_WHITE);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_CYAN);
  
  tft.setCursor(15, 50);
  tft.println("RTC Time:");
  tft.setCursor(15, 90);
  tft.println("Encoder Count:");
  tft.setCursor(15, 130);
  tft.println("Switch (Pin 21):");
  tft.setCursor(15, 160);
  tft.println("Enc Button (Pin 10):");
  tft.setCursor(15, 190);
  tft.println("Vin ADC (VSENS):");
  tft.setCursor(15, 220);
  tft.println("Pump Status (Pin 2):");
  
  tft.drawFastHLine(10, 245, 220, ST77XX_WHITE);
}

void updateDisplay(DateTime now, long encCount, bool swState, bool encBtn, float voltage, bool pumpActive) {
  tft.fillRect(110, 50, 115, 25, ST77XX_BLACK);
  tft.fillRect(140, 90, 90, 25, ST77XX_BLACK);
  tft.fillRect(140, 130, 80, 20, ST77XX_BLACK);
  tft.fillRect(160, 160, 60, 20, ST77XX_BLACK);
  tft.fillRect(120, 190, 100, 20, ST77XX_BLACK);
  tft.fillRect(140, 220, 80, 20, ST77XX_BLACK);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);

  // RTC Time
  tft.setCursor(110, 50);
  char timeBuffer[20];
  sprintf(timeBuffer, "%02d:%02d:%02d", now.hour(), now.minute(), now.second());
  tft.print(timeBuffer);

  // Encoder Count
  tft.setCursor(140, 90);
  tft.setTextSize(2);
  tft.print(encCount);

  // Switch Status
  tft.setTextSize(1);
  tft.setCursor(140, 130);
  tft.setTextColor(swState ? ST77XX_GREEN : ST77XX_RED);
  tft.print(swState ? "CLOSED (ON)" : "OPEN (OFF)");

  // Encoder Button Status
  tft.setCursor(160, 160);
  tft.setTextColor(encBtn ? ST77XX_GREEN : ST77XX_ORANGE);
  tft.print(encBtn ? "PRESSED" : "RELEASED");

  // ADC Voltage
  tft.setCursor(120, 190);
  tft.setTextColor(ST77XX_YELLOW);
  tft.print(voltage);
  tft.print(" V");

  // Pump Status
  tft.setCursor(140, 220);
  tft.setTextColor(pumpActive ? ST77XX_GREEN : ST77XX_RED);
  tft.print(pumpActive ? "ACTIVE" : "IDLE");
}