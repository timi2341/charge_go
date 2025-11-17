#include "Adafruit_INA3221.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

#define SCL_I2C 11
#define SDA_I2C 12

// Create an INA3221 object
Adafruit_INA3221 ina3221;

Adafruit_SSD1306 display(128, 64, &Wire, -1);

void setup() {
  delay(1000);
  Wire.begin(SDA_I2C, SCL_I2C);

  Serial.begin(115200);

  Serial.println("Adafruit INA3221 simple test");

  // Initialize the INA3221
  if (!ina3221.begin(0x40, &Wire)) {  // can use other I2C addresses or buses
    Serial.println("Failed to find INA3221 chip");
    while (1)
      delay(10);
  }
  Serial.println("INA3221 Found!");

  ina3221.setAveragingMode(INA3221_AVG_16_SAMPLES);

  // Set shunt resistances for all channels to 0.1 ohms
  // We have an R100 resistor on the board
  // See https://done.land/components/power/measuringcurrent/viashunt/ina3221/#setting-maximum-current
  for (uint8_t i = 0; i < 3; i++) {
    ina3221.setShuntResistance(i, 0.1);
  }

  // Set a power valid alert to tell us if ALL channels are between the two
  // limits:
  ina3221.setPowerValidLimits(3.0 /* lower limit */, 15.0 /* upper limit */);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for (;;)
      ;
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
}

void loop() {
  // Display voltage and current (in mA) for all three channels
  display.clearDisplay();
  display.setCursor(0, 0);
  for (uint8_t i = 0; i < 3; i++) {
    float voltage = ina3221.getBusVoltage(i);
    float current = ina3221.getCurrentAmps(i) * 1000;  // Convert to mA

    Serial.print("Channel ");
    Serial.print(i+1);
    Serial.print(": Voltage = ");
    Serial.print(voltage, 2);
    Serial.print(" V, Current = ");
    Serial.print(current, 2);
    Serial.println(" mA");


    display.print("CH");
    display.print(i+1);
    display.print(" ");
    display.print(voltage, 2);
    display.print(" V; ");
    display.print(current, 2);
    display.println(" mA");
  }
  display.display();

  Serial.println();
  // Delay for 250ms before the next reading
  delay(250);
}
