#include <Arduino.h>
#include <TFT_eSPI.h>

TFT_eSPI screen;

void setup() {
  Serial.begin(9600);
  Serial.println(F("\nGC9A01 display test"));
  screen.init();
  screen.setRotation(0);
  screen.fillScreen(TFT_BLACK);
  screen.drawCircle(120, 120, 116, TFT_YELLOW);
  screen.setTextDatum(MC_DATUM);
  screen.setTextColor(TFT_YELLOW, TFT_BLACK);
  screen.drawString("TOP", 120, 30, 2);
  screen.drawString("Berlin", 120, 64, 4);
  screen.fillRoundRect(27, 96, 56, 36, 5, TFT_YELLOW);
  screen.setTextColor(TFT_BLACK, TFT_YELLOW);
  screen.drawString("U2", 55, 114, 4);
  screen.setTextColor(TFT_YELLOW, TFT_BLACK);
  screen.drawString("Pankow", 123, 114, 2);
  screen.drawString("3 min", 190, 114, 2);
  screen.drawString("DISPLAY TEST", 120, 154, 2);
  screen.fillRect(84, 175, 24, 10, TFT_RED);
  screen.fillRect(108, 175, 24, 10, TFT_GREEN);
  screen.fillRect(132, 175, 24, 10, TFT_BLUE);
}

void loop() {
  const unsigned long seconds = millis() / 1000;
  Serial.print(F("Uptime (s): "));
  Serial.println(seconds);
  screen.fillRect(75, 194, 90, 20, TFT_BLACK);
  screen.drawNumber(seconds, 120, 204, 2);
  delay(1000);
}
