/* Sweep
 by BARRAGAN <http://barraganstudio.com>
 This example code is in the public domain.

 modified 8 Nov 2013
 by Scott Fitzgerald
 https://www.arduino.cc/en/Tutorial/LibraryExamples/Sweep
*/

#include <Servo.h>
#define PIN_RETRACTED_SW 12
#define PIN_EXTENDED_SW 10
#define PIN_SERVO 9

Servo servo;  // create Servo object to control a servo
// twelve Servo objects can be created on most boards

int pos = 0;    // variable to store the servo position

void setup() {
  pinMode(PIN_RETRACTED_SW, INPUT_PULLUP);
  pinMode(PIN_EXTENDED_SW, INPUT_PULLUP);

  servo.attach(PIN_SERVO);  // attaches the servo on pin 9 to the Servo object
  // servo.write(100);

  // start retracting until switch is hit
  servo.write(100);
  while(digitalRead(PIN_RETRACTED_SW)==HIGH){}

  // start extending until switch is hit
  servo.write(80);
  while(digitalRead(PIN_EXTENDED_SW)==HIGH){}

  // start retracting until switch is hit
  servo.write(100);
  while(digitalRead(PIN_RETRACTED_SW)==HIGH){}
  
  //stop servo
  servo.write(90);
}

void loop() {
}
