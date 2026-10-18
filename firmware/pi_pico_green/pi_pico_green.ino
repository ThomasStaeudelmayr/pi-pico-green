#include <Adafruit_GFX.h>    // Core graphics library
#include <Adafruit_ST7789.h> // Hardware-specific library for ST7789
#include <SPI.h>

// Define pin connections
#define TFT_CS    17
#define TFT_DC    20
#define TFT_RST   16



/*
CS
RA


*/

// Initialize Adafruit ST7789 library using hardware SPI
Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

void setup() {
  Serial.begin(9600);
  Serial.println("ST7789 Test Initializing...");

  // Initialize the display. 
  // Use tft.init(240, 240); for 240x240 screens 
  // Use tft.init(135, 240); for 1.14" 240x135 screens
  tft.init(240, 280); 
  
  // Rotate screen if necessary (0 to 3)
  tft.setRotation(2); 

  // Clear screen to black using hex code (0x0000) or ST77XX_BLACK
  tft.fillScreen(0x0000);

  // Print a basic startup message
  tft.setCursor(10, 50);
  tft.setTextColor(ST77XX_GREEN);
  tft.setTextSize(2);
  tft.println("Pico + ST7789");

  tft.setCursor(10, 90);
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);
  tft.println("Working Successfully!");
}

void loop() {
  // Simple color-cycling loop to verify refresh rate and color accuracy
  tft.fillRect(10, 130, 220, 60, ST77XX_BLUE);
  delay(1000);
  tft.fillRect(10, 130, 220, 60, ST77XX_RED);
  delay(1000);
  tft.fillRect(10, 130, 220, 60, ST77XX_GREEN);
  delay(1000);
}