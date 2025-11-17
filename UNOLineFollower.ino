#include <Ticker.h>
#include <ArduPID.h>
#include <QTRSensors.h>
#include <Servo.h>

#define SENSOR_COUNT 4
const uint8_t sensorPins[SENSOR_COUNT] = { A0, A1, A2, A3 };

int lineSensorReadings[SENSOR_COUNT] = { 0 };

QTRSensors qtr;

//////////////////////////////////////////////////////////////////////
//            PINS
// PIN DEFINITIONS
#define PIN_RETRACTED_SW 8
#define PIN_EXTENDED_SW 9

// MOTOR

#define PIN_ENA_LEFT 3
#define PIN_DIR_1_LEFT 2
#define PIN_DIR_2_LEFT 4
#define PIN_DIR_1_RIGHT 5
#define PIN_DIR_2_RIGHT 7
#define PIN_ENA_RIGHT 11

#define PIN_SERVO 10
Servo servo;
enum ServoState {
  RETRACTED,
  RETRACTING,
  EXTENDED,
  EXTENDING,
  UNKNOWN
};
enum ServoState servoState = UNKNOWN;


//////////////////////////////////////////////////////////////////////
//            TICKER
void blink();
Ticker blinkTick(blink, 500);
void updatePid();
Ticker updatePidTick(updatePid, 25);
void checkArm();
Ticker checkArmTick(checkArm, 10);

//////////////////////////////////////////////////////////////////////
//            ROBOT STATE
class RobotState {
public:
  int speedValue = 100;
  int directionValue = -20;
  bool armState = false;
  bool autoDrive = true;
  int lineDeviation = 0;
};
RobotState state;


ArduPID pidDir;

class PIDState {
public:
  // line deviation is between 0 and 3000, so we want to be in the center at ~1500
  double dirSetpoint = 1500;
  double dirInput = 0;
  double dirOutput = 0;
  double const dirP = 0.13;  // initial value 0.17 = 255/1500 between 1.55-1.7 seems acceptable
  double const dirI = 0;
  double const dirD = 3.9;  // p x 30

  // Constructor with default values
  PIDState() {
  }
};
PIDState pidState;

//////////////////////////////////////////////////////////////////////
//            PID CODE
void updatePid() {
  readLineSensor();
  //input
  pidState.dirInput = state.lineDeviation;

  pidDir.compute();
  // pidDir.debug(&Serial, "myController");

  //output
  // offset to 20 because the robot goes to right when direction is 0
  if (state.autoDrive) {
    state.directionValue = pidState.dirOutput - 20;
  }
  setMotorsSpeedBasedOnState();
}

//////////////////////////////////////////////////////////////////////
//            LINE FOLLOWING CODE
void readLineSensor() {
  state.lineDeviation = qtr.readLineBlack(lineSensorReadings);
}

//////////////////////////////////////////////////////////////////////
//            MOTOR CODE
void setMotorSpeed(int speed, int enPin, int pin1, int pin2) {
  if (speed > 0) {
    digitalWrite(pin1, LOW);
    digitalWrite(pin2, HIGH);
  } else {
    digitalWrite(pin1, HIGH);
    digitalWrite(pin2, LOW);
  }
  // analogWrite(enPin, abs(speed));
  if (enPin == 3) {
    OCR2B=abs(speed);
  }
  if (enPin == 11) {
    OCR2A=abs(speed);
  }
}

void setMotorsSpeedBasedOnState() {
  int stateDirection = state.directionValue;
  // revert direction if speed is back
  int dirAdjustedForSpeedDirection = (state.speedValue > 0 ? stateDirection : -stateDirection) / 2;
  int leftMotorValue = state.speedValue + dirAdjustedForSpeedDirection;
  int rightMotorValue = state.speedValue - dirAdjustedForSpeedDirection;

  setMotorSpeed(leftMotorValue, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(rightMotorValue, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
}

void checkArm() {
  if (servoState == RETRACTING && digitalRead(PIN_RETRACTED_SW) == LOW) {
    servo.write(90);
    servoState = RETRACTED;
    checkArmTick.pause();
  }
  if (servoState == EXTENDING && digitalRead(PIN_EXTENDED_SW) == LOW) {
    servo.write(90);
    servoState = EXTENDED;
    checkArmTick.pause();
  }
}

void setArmState(ServoState newState) {
  if (newState == RETRACTED) {
    servo.write(100);
    servoState = RETRACTING;
    checkArmTick.resume();
  }
  if (newState == EXTENDED) {
    servo.write(80);
    servoState = EXTENDING;
    checkArmTick.resume();
  }
}

int ledState = 0;
void blink() {
  digitalWrite(LED_BUILTIN, ledState ? HIGH : LOW);
  ledState = ledState ? 0 : 1;
}


void setup() {
  // SERIAL
  Serial.begin(115200);
  // LED
  pinMode(LED_BUILTIN, OUTPUT);

  // SERVO
  servo.attach(PIN_SERVO);

  // ARM limit switches
  pinMode(PIN_RETRACTED_SW, INPUT_PULLUP);
  pinMode(PIN_EXTENDED_SW, INPUT_PULLUP);

  // MOTORS
  pinMode(PIN_ENA_LEFT, OUTPUT);
  pinMode(PIN_ENA_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_RIGHT, OUTPUT);
  pinMode(PIN_DIR_2_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_LEFT, OUTPUT);
  pinMode(PIN_DIR_2_LEFT, OUTPUT);

  // set pin 3 & 11 to fast pwm
  TCCR2A = _BV(COM2A1) | _BV(COM2B1) | _BV(WGM21) | _BV(WGM20); // Fast PWM mode
  TCCR2B = _BV(CS20);  // No prescaler

  // line follower
  // See File/Examples/QTRSensors/QTRAExample for more details
  qtr.setTypeAnalog();
  qtr.setSensorPins(sensorPins, SENSOR_COUNT);
  digitalWrite(LED_BUILTIN, HIGH);  // turn on Arduino's LED to indicate we are in calibration mode

  // analogRead() takes about 0.1 ms on an AVR.
  // 0.1 ms per sensor * 4 samples per sensor read (default) * 4 sensors
  // * 10 reads per calibrate() call = ~16 ms per calibrate() call.
  // Call calibrate() 600 times to make calibration take about 10 seconds.
  // for (uint16_t i = 0; i < 300; i++)
  // {
  //   qtr.calibrate();
  // }
  {
    qtr.calibrate();
    // for (int i = 0; i < SENSOR_COUNT; i++) {
    //   qtr.calibrationOn.minimum[i] = minCalibration;
    //   qtr.calibrationOn.maximum[i] = maxCalibration;
    // }
    qtr.calibrationOn.minimum[0] = 3;
    qtr.calibrationOn.minimum[1] = 4;
    qtr.calibrationOn.minimum[2] = 2;
    qtr.calibrationOn.minimum[3] = 3;

    qtr.calibrationOn.maximum[0] = 40;
    qtr.calibrationOn.maximum[1] = 19;
    qtr.calibrationOn.maximum[2] = 13;
    qtr.calibrationOn.maximum[3] = 65;
  }
  digitalWrite(LED_BUILTIN, LOW);  // turn off Arduino's LED to indicate we are through with calibration




  // PID
  pidDir.begin(&pidState.dirInput, &pidState.dirOutput, &pidState.dirSetpoint, pidState.dirP, pidState.dirI, pidState.dirD);
  pidDir.setOutputLimits(-150, 150);
  // pidDir.setDeadBand(-20, 20);
  pidDir.setDirection(BACKWARD);

  // TICKS
  blinkTick.start();
  updatePidTick.start();
  setArmState(RETRACTED);
}

void loop() {
  // read the value from the sensor:
  blinkTick.update();
  updatePidTick.update();
  checkArmTick.update();
}
