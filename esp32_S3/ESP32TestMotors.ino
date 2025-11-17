#define PIN_ENA_RIGHT 6
#define PIN_DIR_2_RIGHT 5
#define PIN_DIR_1_RIGHT 4
#define PIN_DIR_2_LEFT 3
#define PIN_DIR_1_LEFT 2
#define PIN_ENA_LEFT 1

#define RGB_BUILTIN 21

#define MOTOR_SPEED  150// at 110 it didn't move but at 150 it was too fast

void setMotorSpeed(int speed, int enPin, int pin1, int pin2) {
  if (speed > 0) {
    digitalWrite(pin1, LOW);
    digitalWrite(pin2, HIGH);
  } else {
    digitalWrite(pin1, HIGH);
    digitalWrite(pin2, LOW);
  }
  ledcWrite(enPin, abs(speed));
}

void setup() {
  rgbLedWrite(RGB_BUILTIN, 100, 0, 0);  //red

  ledcAttach(PIN_ENA_LEFT, 1000, 8);
  ledcAttach(PIN_ENA_RIGHT, 1000, 8);
  pinMode(PIN_DIR_1_RIGHT, OUTPUT);
  pinMode(PIN_DIR_2_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_LEFT, OUTPUT);
  pinMode(PIN_DIR_2_LEFT, OUTPUT);

  // MOVE FORWARD
  setMotorSpeed(MOTOR_SPEED+4, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(MOTOR_SPEED, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
  delay(1000);
  // STOP
  setMotorSpeed(0, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(0, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
  delay(1000);
  // MOVE BACKWARD
  setMotorSpeed(-MOTOR_SPEED, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(-MOTOR_SPEED, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
  delay(1000);
  // STOP
  setMotorSpeed(0, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(0, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
  delay(1000);
  // MOVE RIGHT (left wheel should move forward)
  setMotorSpeed(MOTOR_SPEED, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(0, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
  delay(1000);
  // MOVE LEFT (right wheel should move forward)
  setMotorSpeed(0, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(MOTOR_SPEED, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
  delay(1000);
  // STOP
  setMotorSpeed(0, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(0, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
  delay(1000);

  rgbLedWrite(RGB_BUILTIN, 0, 100, 0);  //green
}

void loop() {
  // put your main code here, to run repeatedly:
}
