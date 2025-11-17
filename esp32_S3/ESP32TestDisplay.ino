#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

/ Declaration for an SSD1306 display connected to I2C (SDA, SCL pins)
// The pins for I2C are defined by the Wire-library.
// On an arduino ESP32: Define them with Wire.begin(SDA, SCL)
Adafruit_SSD1306 display(128, 64, &Wire, -1);

void setup()
{
  Wire.begin(12,11);
    if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for (;;)
      ;
  }
  display.clearDisplay();
  display.setTextSize(5);
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.print("DONE");
  display.display();
  
  delay(500);
  
  Serial.begin(115200);
  
}

void loop()
{
}
