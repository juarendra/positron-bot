#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// WeAct ST7735 wiring supplied by the user.
static constexpr int PIN_SCLK = 22;  // LCD SCL
static constexpr int PIN_MOSI = 21;  // LCD SDA
static constexpr int PIN_RST  = 19;
static constexpr int PIN_DC   = 4;
static constexpr int PIN_CS   = 27;
static constexpr int PIN_BL   = 14;

// Software SPI is intentional: this removes ESP32 GPIO-matrix/SPI-host variables.
static Adafruit_ST7735 tft(PIN_CS, PIN_DC, PIN_MOSI, PIN_SCLK, PIN_RST);

void drawTextTest() {
  tft.fillScreen(ST77XX_WHITE);
  tft.setTextWrap(false);
  tft.setTextColor(ST77XX_BLACK);
  tft.setTextSize(2);
  tft.setCursor(18, 8);
  tft.print("LCD OK?");
  tft.setTextSize(1);
  tft.setCursor(28, 40);
  tft.print("WeAct ST7735");
  tft.setCursor(34, 55);
  tft.print("128 x 160");
  tft.setCursor(15, 75);
  tft.print("SCL22 SDA21");
  tft.setCursor(15, 90);
  tft.print("RST19 DC04 CS14");
  tft.setCursor(45, 105);
  tft.print("BL27");
  tft.drawRect(0, 0, tft.width(), tft.height(), ST77XX_YELLOW);
}


void setup() {
  Serial.begin(115200);
  delay(200);

  // WeAct's documented variant uses active-low backlight and black-tab init.
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, LOW);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(0);
  tft.setTextWrap(false);
  drawTextTest();

  Serial.println();
  Serial.println("Adafruit ST7735 diagnostic started");
  Serial.println("Software SPI: SCLK=22 MOSI=21 RST=19 DC=4 CS=27 BL=14");
  Serial.println("Backlight: static LOW");
}

void loop() {
  delay(1000);
}
