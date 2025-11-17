#define PIN_ENA_LEFT 6
#define PIN_DIR_2_LEFT 8
#define PIN_DIR_1_LEFT 11
#define PIN_DIR_2_RIGHT 4
#define PIN_DIR_1_RIGHT 7
#define PIN_ENA_RIGHT 5

#define MOTOR_SPEED 120

void setMotorSpeed(int speed, int enPin, int pin1, int pin2) {
  if (speed > 0) {
    digitalWrite(pin1, LOW);
    digitalWrite(pin2, HIGH);
  } else {
    digitalWrite(pin1, HIGH);
    digitalWrite(pin2, LOW);
  }
  if (enPin == PIN_ENA_RIGHT) {
    analogWrite(PIN_ENA_RIGHT, abs(speed));
  }
  if (enPin == PIN_ENA_LEFT) {
    analogWrite(PIN_ENA_LEFT, abs(speed));
  }
}

void setup() {
  pinMode(PIN_ENA_LEFT, OUTPUT);
  pinMode(PIN_ENA_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_RIGHT, OUTPUT);
  pinMode(PIN_DIR_2_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_LEFT, OUTPUT);
  pinMode(PIN_DIR_2_LEFT, OUTPUT);

  // MOVE FORWARD
  setMotorSpeed(MOTOR_SPEED, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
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
}

void loop() {
  // put your main code here, to run repeatedly:
}
