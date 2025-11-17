#include <Ticker.h>
#include <ArduPID.h>
#include <QTRSensors.h>
#include <Servo.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

//////////////////////////////////////////////////////////////////////
//            LINE SENSORS
#define SENSOR_COUNT 4
const uint8_t sensorPins[SENSOR_COUNT] = { A0, A1, A2, A3 };
int lineSensorReadings[SENSOR_COUNT] = { 0 };

QTRSensors qtr;

//////////////////////////////////////////////////////////////////////
//            MOTOR
#define PIN_ENA_LEFT 6
#define PIN_DIR_2_LEFT 8
#define PIN_DIR_1_LEFT 11
#define PIN_DIR_2_RIGHT 4
#define PIN_DIR_1_RIGHT 7
#define PIN_ENA_RIGHT 5

//////////////////////////////////////////////////////////////////////
//            SERVO
#define PIN_RETRACTED_SW 12
#define PIN_EXTENDED_SW 10
#define PIN_SERVO 9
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
//            DISPLAY
Adafruit_SSD1306 display(128, 64, &Wire, -1);

//////////////////////////////////////////////////////////////////////
//            TICKER
void blink();
Ticker blinkTick(blink, 500);
void updatePidAndMotors();
Ticker updatePidAndMotorsTick(updatePidAndMotors, 15);
void checkArm();
Ticker checkArmTick(checkArm, 10);
void showOnDisplay();
Ticker showOnDisplayTick(showOnDisplay, 100);

//////////////////////////////////////////////////////////////////////
//            ROBOT STATE & PID STATE
#define DIR_OFFSET -7
#define PID_DIR_CAP 125
class RobotState {
public:
  int speedValue = 87;
  int directionValue = DIR_OFFSET;
  bool armState = false;
  bool autoDrive = true;
  int lineDeviation = 0;
};
RobotState state;


ArduPID pidDir;

class PIDState {
public:
  // line deviation is between 0 and 3000, so we want to be in the center at ~1500
  double dirSetpoint = 1650;
  double dirInput = 0;
  double dirOutput = 0;
  double const dirP = 0.17;  // initial value 0.17 = 255/1500 between 1.55-1.7 seems acceptable
  double const dirI = 0;
  double const dirD = 3.3;  // p x 30
  // double const dirD = 0;  // p x 30

  // Constructor with default values
  PIDState() {
  }
};
PIDState pidState;

//////////////////////////////////////////////////////////////////////
//            PID & MOTOR CODE
void updatePidAndMotors() {
  readLineSensor();
  //input
  pidState.dirInput = state.lineDeviation;

  pidDir.compute();
  // pidDir.debug(&Serial, "myController");

  // output
  // offset to because the robot goes to right when direction is 0
  if (state.autoDrive) {
    state.directionValue = pidState.dirOutput + DIR_OFFSET;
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
  if (enPin == PIN_ENA_RIGHT) {
    analogWrite(PIN_ENA_RIGHT, abs(speed));
  }
  if (enPin == PIN_ENA_LEFT) {
    analogWrite(PIN_ENA_LEFT, abs(speed));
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

//////////////////////////////////////////////////////////////////////
//            ARM CODE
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

//////////////////////////////////////////////////////////////////////
//            BLINK CODE
int ledState = 0;
void blink() {
  digitalWrite(LED_BUILTIN, ledState ? HIGH : LOW);
  ledState = ledState ? 0 : 1;
}

//////////////////////////////////////////////////////////////////////
//            DISPLAY CODE
void showOnDisplay() {
  display.clearDisplay();
  display.setTextSize(1);
  // display current values of sensors
  for (int i=0;i<SENSOR_COUNT; i++){
    display.setCursor(32*i,0);
    display.print(lineSensorReadings[i]);
  }
  // show current size
  display.setTextSize(2);
  display.setCursor(0, 16);
  display.print(state.lineDeviation);
  // display current values of sensors
  display.setTextSize(1);
  for (int i=0;i<SENSOR_COUNT; i++){
    display.setCursor(32*i,32);
    display.print(qtr.calibrationOn.minimum[i]);
  }

    for (int i=0;i<SENSOR_COUNT; i++){
    display.setCursor(32*i,48);
    display.print(qtr.calibrationOn.maximum[i]);
  }
  display.display();
}


void setup() {
  // SERIAL
  // Serial.begin(115200);
  
  // LED
  pinMode(LED_BUILTIN, OUTPUT);

  // SERVO
  pinMode(PIN_SERVO, OUTPUT);
  servo.attach(PIN_SERVO);
  // servo.write(90);

  // ARM limit switches
  pinMode(PIN_RETRACTED_SW, INPUT_PULLUP);
  pinMode(PIN_EXTENDED_SW, INPUT_PULLUP);

  // Display
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for (;;)
      ;
  }
  display.clearDisplay();
  display.setTextSize(5);
  display.setTextColor(SSD1306_WHITE);

  // MOTORS
  pinMode(PIN_ENA_LEFT, OUTPUT);
  pinMode(PIN_ENA_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_RIGHT, OUTPUT);
  pinMode(PIN_DIR_2_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_LEFT, OUTPUT);
  pinMode(PIN_DIR_2_LEFT, OUTPUT);

  // LINE FOLLOWER
  for (int i = 0;i< SENSOR_COUNT;i++){
    pinMode(sensorPins[i], INPUT);
  }
  qtr.setTypeAnalog();
  qtr.setSensorPins(sensorPins, SENSOR_COUNT);
  digitalWrite(LED_BUILTIN, HIGH);  // turn on Arduino's LED to indicate we are in calibration mode

  // analogRead() takes about 0.1 ms on an AVR.
  // 0.1 ms per sensor * 4 samples per sensor read (default) * 4 sensors
  // * 10 reads per calibrate() call = ~16 ms per calibrate() call.
  // Call calibrate() 600 times to make calibration take about 10 seconds.
  for (uint16_t i = 0; i < 600; i++)
  {
    qtr.calibrate();
  }
  // {
  //   qtr.calibrate();
  //   // for (int i = 0; i < SENSOR_COUNT; i++) {
  //   //   qtr.calibrationOn.minimum[i] = minCalibration;
  //   //   qtr.calibrationOn.maximum[i] = maxCalibration;
  //   // }
  //   qtr.calibrationOn.minimum[0] = 2;
  //   qtr.calibrationOn.minimum[1] = 3;
  //   qtr.calibrationOn.minimum[2] = 0;
  //   qtr.calibrationOn.minimum[3] = 2;

  //   qtr.calibrationOn.maximum[0] = 81;
  //   qtr.calibrationOn.maximum[1] = 32;
  //   qtr.calibrationOn.maximum[2] = 5;
  //   qtr.calibrationOn.maximum[3] = 27;
  // }
  digitalWrite(LED_BUILTIN, LOW);  // turn off Arduino's LED to indicate we are through with calibration




  // PID
  pidDir.begin(&pidState.dirInput, &pidState.dirOutput, &pidState.dirSetpoint, pidState.dirP, pidState.dirI, pidState.dirD);
  pidDir.setOutputLimits(-PID_DIR_CAP, PID_DIR_CAP);
  pidDir.setDirection(BACKWARD);

  // TICKS
  blinkTick.start();
  updatePidAndMotorsTick.start();
  showOnDisplayTick.start();
  setArmState(EXTENDED);
}

void loop() {
  // read the value from the sensor:
  blinkTick.update();
  updatePidAndMotorsTick.update();
  checkArmTick.update();
  showOnDisplayTick.update();
}
