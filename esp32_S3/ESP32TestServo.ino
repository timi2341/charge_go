#include <ESP32Servo.h>

#define PIN_SERVO 13
#define PIN_RETRACTED_SW 14
#define PIN_EXTENDED_SW 15
#define RGB_BUILTIN 21

Servo servo;  // create Servo object to control a servo


void setup() {
  pinMode(PIN_RETRACTED_SW, INPUT_PULLUP);
  pinMode(PIN_EXTENDED_SW, INPUT_PULLUP);

  pinMode(PIN_SERVO, OUTPUT);
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  servo.setPeriodHertz(50);             // standard 50 hz servo
  servo.attach(PIN_SERVO, 1000, 2000);  // attaches the servo on pin 18 to the servo object

  neopixelWrite(RGB_BUILTIN, 100, 0, 0);  //red
  // start retracting until switch is hit
  servo.write(100);
  while (digitalRead(PIN_RETRACTED_SW) == HIGH) {}

  neopixelWrite(RGB_BUILTIN, 0, 0, 100);  //blue
  // start extending until switch is hit
  servo.write(80);
  while (digitalRead(PIN_EXTENDED_SW) == HIGH) {}

  neopixelWrite(RGB_BUILTIN, 100, 0, 0);  //red
  // start retracting until switch is hit
  servo.write(100);
  while (digitalRead(PIN_RETRACTED_SW) == HIGH) {}

  neopixelWrite(RGB_BUILTIN, 0, 100, 0);  //green

  //stop servo
  servo.write(90);
}

void loop() {
}
