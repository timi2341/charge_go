#include <QTRSensors.h>
#include <Wire.h>
#include <ESP32Servo.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_INA3221.h>
#include <ArduPID.h>
#include <TickTwo.h>

#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>


#define RGB_BUILTIN 21

//////////////////////////////////////////////////////////////////////
//            MOTOR PINS & CONSTANTS
#define PIN_ENA_RIGHT 6
#define PIN_DIR_2_RIGHT 5
#define PIN_DIR_1_RIGHT 4
#define PIN_DIR_2_LEFT 3
#define PIN_DIR_1_LEFT 2
#define PIN_ENA_LEFT 1

#define MOTOR_SPEED_AUTO_DRIVE 125
#define COMPENSATE_DIRECTION -3
#define MAX_DIRECTION_AUTO_DRIVE 125

//////////////////////////////////////////////////////////////////////
//            LINE SENSORS
#define SENSOR_COUNT 4
const uint8_t sensorPins[] = { 7, 8, 9, 10 };
uint16_t sensorValues[SENSOR_COUNT];
QTRSensors qtr;

//////////////////////////////////////////////////////////////////////
//            I2C & DISPLAY & CURRENT SENSOR
#define SCL_I2C 11
#define SDA_I2C 12
#define DISPLAY_ADDRESS 0x3C
Adafruit_SSD1306 display(128, 64, &Wire, -1);

#define CHANNELS 3
#define INA3221_ADDRESS 0x40  // Possible addresses: 0x40, 0x41, 0x42, 0x43
Adafruit_INA3221 ina3221;

//////////////////////////////////////////////////////////////////////
//            SERVO
#define PIN_SERVO 13
#define PIN_RETRACTED_SW 14
#define PIN_EXTENDED_SW 15
Servo servo;
enum ServoState {
  RETRACTED,
  RETRACTING,
  EXTENDED,
  EXTENDING,
  UNKNOWN
};

//////////////////////////////////////////////////////////////////////
//            TICKERS
void notifyClients();
TickTwo notifyClientsTick(notifyClients, 250);

void updatePidAndMotorStateBasedOnLineReadings();
TickTwo updatePidAndMotorStateBasedOnLineReadingsTick(updatePidAndMotorStateBasedOnLineReadings, 50);

void showOnDisplay();
TickTwo showOnDisplayTick(showOnDisplay, 100);

void measureCurrent();
TickTwo measureCurrentTick(measureCurrent, 200);

void runCalibration();
TickTwo runCalibrationTick(runCalibration, 5);

//////////////////////////////////////////////////////////////////////
//            PID
ArduPID *pidDir;

//////////////////////////////////////////////////////////////////////
//            NETWORK & WEBSERVER
const char *ssid = "Flappy mercusys";
const char *password = "cocacola";
// const char *ssid = "Tutu Residence";
// const char *password = "57244280";
// const char *ssid = "Flappy2.4";
// const char *password = "cocacola";

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

//////////////////////////////////////////////////////////////////////
//            ROBOT STATE
class RobotState {
public:
  int speed = 0;
  int direction = 0;
  bool armState = false;
  bool autoDrive = false;
  int lineDeviation = 0;
  bool displayPowerData = false;

  float voltageESP = 0;
  float currentESP = 0;
  float voltageMotors = 0;
  float currentMotors = 0;
  float voltageCharge = 0;
  float currentCharge = 0;

  float energyESP = 0;
  float energyMotors = 0;
  float energyCharge = 0;

  int calibrate = 0;  // The number of passes remaining to calibrate the sensor

  ServoState servoState = UNKNOWN;
};
RobotState state;

class PIDState {
public:
  double dirSetpoint = 1650;
  double dirInput = 0;
  double dirOutput = 0;
  double dirP = 0.1;  //0.25 seems ok
  double dirI = 0;
  double dirD = 7.5;  //100 is too much

  // Constructor with default values
  PIDState() {
  }
};
PIDState pidState;

//////////////////////////////////////////////////////////////////////
//            WEBSOCKET
String getCurrentJSONState() {
  StaticJsonDocument<200> doc;
  doc["speed"] = state.speed;
  doc["direction"] = state.direction;
  doc["armState"] = state.armState;
  doc["autoDrive"] = state.autoDrive;
  doc["lineDeviation"] = state.lineDeviation;
  doc["displayPowerData"] = state.displayPowerData;

  doc["dirInput"] = pidState.dirInput;
  doc["dirOutput"] = pidState.dirOutput;
  doc["dirP"] = pidState.dirP;
  doc["dirI"] = pidState.dirI;
  doc["dirD"] = pidState.dirD;

  doc["voltage"]["esp"] = state.voltageESP;
  doc["voltage"]["motors"] = state.voltageMotors;
  doc["voltage"]["charge"] = state.voltageCharge;

  doc["current"]["esp"] = state.currentESP;
  doc["current"]["motors"] = state.currentMotors;
  doc["current"]["charge"] = state.currentCharge;

  doc["energy"]["esp"] = state.energyESP;
  doc["energy"]["motors"] = state.energyMotors;
  doc["energy"]["charge"] = state.energyCharge;

  doc["calibrate"] = state.calibrate;

  String jsonString;
  serializeJson(doc, jsonString);
  return jsonString;
}

void notifyClients() {
  ws.textAll(getCurrentJSONState());
}

void handleWebSocketMessage(void *arg, uint8_t *data, size_t len) {
  AwsFrameInfo *info = (AwsFrameInfo *)arg;
  if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
    data[len] = 0;
    // Serial.printf("WebSocket received data: '%s'\n", (char *)data);

    StaticJsonDocument<200> doc;
    DeserializationError error = deserializeJson(doc, (char *)data);

    if (error) {
      Serial.println("JSON parsing failed!");
      return;
    }

    if (doc.containsKey("speed")) {
      state.speed = doc["speed"];
      // Serial.printf("Updated speed: %d\n", state.speed);
    }
    if (doc.containsKey("direction")) {
      state.direction = doc["direction"];
      // Serial.printf("Updated direction: %d\n", state.direction);
    }
    if (doc.containsKey("armState")) {
      state.armState = doc["armState"];
      if (state.armState)
        setArmState(EXTENDED);
      else
        setArmState(RETRACTED);
      // Serial.printf("Arm state changed: %s\n", state.armState ? "ON" : "OFF");
    }
    if (doc.containsKey("autoDrive")) {
      state.autoDrive = doc["autoDrive"];
      // Serial.printf("AutoDrive state changed: %s\n", state.autoDrive ? "ON" : "OFF");
    }
    if (doc.containsKey("dirP")) {
      pidState.dirP = doc["dirP"];
      // Serial.printf("dirP state changed: %f\n", pidState.dirP);
      delete pidDir;
      pidDir = new ArduPID();
      pidDir->begin(&pidState.dirInput, &pidState.dirOutput, &pidState.dirSetpoint, pidState.dirP, pidState.dirI, pidState.dirD);
      pidDir->setDirection(BACKWARD);
      pidDir->setOutputLimits(-MAX_DIRECTION_AUTO_DRIVE, MAX_DIRECTION_AUTO_DRIVE);
    }
    if (doc.containsKey("dirI")) {
      pidState.dirI = doc["dirI"];
      // Serial.printf("dirI state changed: %f\n", pidState.dirI);
      delete pidDir;
      pidDir = new ArduPID();
      pidDir->begin(&pidState.dirInput, &pidState.dirOutput, &pidState.dirSetpoint, pidState.dirP, pidState.dirI, pidState.dirD);
      pidDir->setDirection(BACKWARD);
      pidDir->setOutputLimits(-MAX_DIRECTION_AUTO_DRIVE, MAX_DIRECTION_AUTO_DRIVE);
    }
    if (doc.containsKey("dirD")) {
      pidState.dirD = doc["dirD"];
      // Serial.printf("dirD state changed: %f\n", pidState.dirD);
      delete pidDir;
      pidDir = new ArduPID();
      pidDir->begin(&pidState.dirInput, &pidState.dirOutput, &pidState.dirSetpoint, pidState.dirP, pidState.dirI, pidState.dirD);
      pidDir->setDirection(BACKWARD);
      pidDir->setOutputLimits(-MAX_DIRECTION_AUTO_DRIVE, MAX_DIRECTION_AUTO_DRIVE);
    }
    if (doc.containsKey("displayPowerData")) {
      state.displayPowerData = doc["displayPowerData"];
      // Serial.printf("displayPowerData state changed: %s\n", state.displayPowerData ? "ON" : "OFF");
    }
    if (doc.containsKey("calibrate")) {
      // Serial.printf("Calibrating sensor");
      state.calibrate = doc["calibrate"];

      for (int i = 0; i < SENSOR_COUNT; i++) {
        qtr.calibrationOn.minimum[i] = 1024;
        qtr.calibrationOn.maximum[i] = 0;
      }
      // stop displaying robot data because calibration should display the calibration count
      showOnDisplayTick.stop();
      runCalibrationTick.start();
    }
  }
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
             void *arg, uint8_t *data, size_t len) {
  StaticJsonDocument<200> doc;
  String jsonString;
  switch (type) {
    case WS_EVT_CONNECT:
      Serial.printf("WebSocket client #%u connected\n", client->id());
      client->text(getCurrentJSONState());
      break;
    case WS_EVT_DISCONNECT:
      Serial.printf("WebSocket client #%u disconnected\n", client->id());
      break;
    case WS_EVT_DATA:
      handleWebSocketMessage(arg, data, len);
      break;
    default:
      break;
  }
}

void initWebSocket() {
  ws.onEvent(onEvent);
  server.addHandler(&ws);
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
  ledcWrite(enPin, min(abs(speed), 255));  // make sure we are not going over the maximum resolution
}

void setMotorsSpeedBasedOnState() {
  int stateDirection = state.direction;

  int dirAdjustedForSpeedDirection = (state.speed > 0 ? stateDirection : -stateDirection) / 2;
  int leftMotorValue = state.speed + dirAdjustedForSpeedDirection;
  int rightMotorValue = state.speed - dirAdjustedForSpeedDirection;

  setMotorSpeed(leftMotorValue, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(rightMotorValue, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
}

//////////////////////////////////////////////////////////////////////
//            LINE FOLLOWING CODE

void readLineSensor() {
  state.lineDeviation = qtr.readLineBlack(sensorValues);
}

void runCalibration() {
  if (state.calibrate <= 0) {
    // Calibration complete, stop the ticker and resume normal operation
    runCalibrationTick.stop();
    showOnDisplayTick.start();
    return;
  }

  // Perform one calibration pass
  qtr.calibrate();
  state.calibrate--;

  // Update display every 10 iterations
  if (state.calibrate % 10 == 0) {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.setTextSize(2);
    display.print("Cal:");
    display.setCursor(0, 16);
    display.setTextSize(2);
    display.print(state.calibrate);
    display.setTextSize(1);
    // show min
    for (int i = 0; i < SENSOR_COUNT; i++) {
      display.setCursor(32 * i, 32);
      display.print(qtr.calibrationOn.minimum[i]);
    }
    // show max
    for (int i = 0; i < SENSOR_COUNT; i++) {
      display.setCursor(32 * i, 48);
      display.print(qtr.calibrationOn.maximum[i]);
    }

    display.display();
  }
}

//////////////////////////////////////////////////////////////////////
//            CURRENT SENSOR CODE
unsigned long lastTimeMeasurementCurrent = 0;
void measureCurrent() {
  unsigned long currentTime = millis();
  unsigned int elapsedTimeSinceLastMeasurement = currentTime - lastTimeMeasurementCurrent;
  lastTimeMeasurementCurrent = currentTime;

  state.voltageESP = ina3221.getBusVoltage(0);          // CH1 measures ESP + Servo + IR leds
  state.currentESP = ina3221.getCurrentAmps(0) * 1000;  // Convert to mA

  state.voltageMotors = ina3221.getBusVoltage(1);          // CH2 measures HBridge
  state.currentMotors = ina3221.getCurrentAmps(1) * 1000;  // Convert to mA

  state.voltageCharge = ina3221.getBusVoltage(2);          // CH3 measures charging
  state.currentCharge = ina3221.getCurrentAmps(2) * 1000;  // Convert to mA

  state.energyESP += elapsedTimeSinceLastMeasurement * state.voltageESP * state.currentESP / 3600000;
  state.energyMotors += elapsedTimeSinceLastMeasurement * state.voltageMotors * state.currentMotors / 3600000;
  state.energyCharge += elapsedTimeSinceLastMeasurement * state.voltageCharge * state.currentCharge / 3600000;
}

//////////////////////////////////////////////////////////////////////
//            PID CODE
void updatePidAndMotorStateBasedOnLineReadings() {
  readLineSensor();

  //input
  pidState.dirInput = state.lineDeviation;

  pidDir->compute();
  // pidDir.debug(&Serial, "myController");

  //output
  if (state.autoDrive) {
    state.direction = pidState.dirOutput + COMPENSATE_DIRECTION;
    // state.speed = MOTOR_SPEED_AUTO_DRIVE;
  }

  setMotorsSpeedBasedOnState();
}

//////////////////////////////////////////////////////////////////////
//            ARM CODE
// Interrupt handlers for when the switch
void IRAM_ATTR retractedSwitchISR() {
  if (state.servoState == RETRACTING) {
    servo.write(90);
    state.servoState = RETRACTED;
  }
}

void IRAM_ATTR extendedSwitchISR() {
  if (state.servoState == EXTENDING) {
    servo.write(90);
    state.servoState = EXTENDED;
  }
}

void setArmState(ServoState newState) {
  if (newState == RETRACTED && state.servoState != RETRACTED) {
    servo.write(100);
    state.servoState = RETRACTING;
  }
  if (newState == EXTENDED && state.servoState != EXTENDED) {
    servo.write(80);
    state.servoState = EXTENDING;
  }
}


//////////////////////////////////////////////////////////////////////
//            DISPLAY CODE
void showOnDisplay() {
  if (!state.displayPowerData)
    showOnDisplayLineData();
  else
    showOnDisplayPowerData();
}

void showOnDisplayLineData() {
  display.clearDisplay();
  display.setTextSize(1);
  // display current values of sensors
  for (int i = 0; i < SENSOR_COUNT; i++) {
    display.setCursor(32 * i, 0);
    display.print(sensorValues[i]);
  }
  // show current line deviation
  display.setTextSize(2);
  display.setCursor(0, 16);
  display.print(state.lineDeviation);
  // display current values of sensors
  display.setTextSize(1);
  for (int i = 0; i < SENSOR_COUNT; i++) {
    display.setCursor(32 * i, 32);
    display.print(qtr.calibrationOn.minimum[i]);
  }

  for (int i = 0; i < SENSOR_COUNT; i++) {
    display.setCursor(32 * i, 48);
    display.print(qtr.calibrationOn.maximum[i]);
  }
  display.display();
}


void showOnDisplayPowerData() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(0, 0);

  display.setTextSize(2);
  display.print("ESP:");
  display.print((int)(state.voltageESP * state.currentESP));
  display.setCursor(114, 0);
  display.setTextSize(1);
  display.println("mW");

  display.setTextSize(2);
  display.setCursor(0, 16);
  display.print("MOT:");
  display.print((int)(state.voltageMotors * state.currentMotors));
  display.setCursor(114, 16);
  display.setTextSize(1);
  display.println("mW");

  display.setTextSize(2);
  display.setCursor(0, 32);
  display.print("CHR:");
  display.print((int)(state.voltageCharge * state.currentCharge));
  display.setCursor(114, 32);
  display.setTextSize(1);
  display.println("mW");

  display.display();
}

//////////////////////////////////////////////////////////////////////
//            LOOP
void loop() {
  ws.cleanupClients();

  notifyClientsTick.update();
  updatePidAndMotorStateBasedOnLineReadingsTick.update();
  showOnDisplayTick.update();
  measureCurrentTick.update();
  runCalibrationTick.update();

  if (state.currentCharge > 3)
    neopixelWrite(RGB_BUILTIN, 0, RGB_BRIGHTNESS, 0);  // green we are charging
  else
    neopixelWrite(RGB_BUILTIN, 0, 0, RGB_BRIGHTNESS);  // blue, ready to charge
}

//////////////////////////////////////////////////////////////////////
//            SETUP
const char index_html[] PROGMEM = "<!DOCTYPE html>\r\n<html>\r\n  <head>\r\n    <title>Charge & Go</title>\r\n    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\" />\r\n    <link rel=\"icon\" href=\"data:,\" />\r\n    <!-- Include Chart.js library -->\r\n    <script src=\"https://cdn.jsdelivr.net/npm/chart.js\"></script>\r\n    <style>\r\n      html {\r\n        font-family: Arial, Helvetica, sans-serif;\r\n        text-align: center;\r\n      }\r\n      .content {\r\n        padding: 20px;\r\n        max-width: 600px;\r\n        margin: 0 auto;\r\n      }\r\n      h1 {\r\n        font-size: 1.2rem;\r\n        color: white;\r\n      }\r\n      h2 {\r\n        font-size: 1.5rem;\r\n        font-weight: bold;\r\n        color: #143642;\r\n      }\r\n      .topnav {\r\n        overflow: hidden;\r\n        background-color: #143642;\r\n      }\r\n      body {\r\n        margin: 0;\r\n      }\r\n      .button {\r\n        padding: 15px 15px;\r\n        font-size: 16px;\r\n        text-align: center;\r\n        outline: none;\r\n        color: #fff;\r\n        background-color: #0f8b8d;\r\n        border: none;\r\n        border-radius: 5px;\r\n        -webkit-touch-callout: none;\r\n        -webkit-user-select: none;\r\n        -khtml-user-select: none;\r\n        -moz-user-select: none;\r\n        -ms-user-select: none;\r\n        user-select: none;\r\n        -webkit-tap-highlight-color: rgba(0, 0, 0, 0);\r\n      }\r\n      .button:active {\r\n        background-color: #0f8b8d;\r\n        box-shadow: 2px 2px #cdcdcd;\r\n        transform: translateY(2px);\r\n      }\r\n      .state {\r\n        font-size: 1.5rem;\r\n        color: #8c8c8c;\r\n        font-weight: bold;\r\n      }\r\n      .switch {\r\n        position: relative;\r\n        display: inline-block;\r\n        width: 50px;\r\n        height: 24px;\r\n      }\r\n      .switch input {\r\n        display: none;\r\n      }\r\n      .slider {\r\n        position: absolute;\r\n        cursor: pointer;\r\n        inset: 0;\r\n        background: #ccc;\r\n        border-radius: 24px;\r\n        transition: 0.3s;\r\n      }\r\n      .slider::before {\r\n        content: \"\";\r\n        position: absolute;\r\n        width: 18px;\r\n        height: 18px;\r\n        left: 3px;\r\n        bottom: 3px;\r\n        background: #fff;\r\n        border-radius: 50%;\r\n        transition: 0.3s;\r\n      }\r\n      input:checked + .slider {\r\n        background: #2196f3;\r\n      }\r\n      input:checked + .slider::before {\r\n        transform: translateX(26px);\r\n      }\r\n      /* Single message box with different styles */\r\n      .message {\r\n        padding: 10px;\r\n        margin: 10px auto;\r\n        border-radius: 4px;\r\n        max-width: 600px;\r\n      }\r\n      .error {\r\n        background-color: #ffebee;\r\n        color: #c62828;\r\n        border: 1px solid #ef9a9a;\r\n      }\r\n      .connecting {\r\n        background-color: #e3f2fd;\r\n        color: #1565c0;\r\n        border: 1px solid #90caf9;\r\n      }\r\n      .connected {\r\n        background-color: #e8f5e9;\r\n        color: #2e7d32;\r\n        border: 1px solid #a5d6a7;\r\n      }\r\n      /* Color coding for telemetry */\r\n      .controller {\r\n        color: blue;\r\n      }\r\n      .motors {\r\n        color: goldenrod;\r\n      }\r\n      .charge {\r\n        color: green;\r\n      }\r\n      .battery {\r\n        color: purple;\r\n      }\r\n      /* Center the joystick */\r\n      #joyDiv {\r\n        width: 200px;\r\n        height: 200px;\r\n        margin: 0 auto 20px auto;\r\n      }\r\n      .telemetry-container {\r\n        display: flex;\r\n        flex-wrap: wrap;\r\n        justify-content: space-between;\r\n      }\r\n      @media (max-width: 600px) {\r\n        .telemetry-container {\r\n          flex-direction: column;\r\n          align-items: center;\r\n        }\r\n        .telemetry-container > div {\r\n          text-align: center;\r\n        }\r\n      }\r\n    </style>\r\n    <script src=\"https://bobboteck.github.io/joy/joy.js\"></script>\r\n  </head>\r\n  <body>\r\n    <div class=\"topnav\">\r\n      <h1>Charge & Go</h1>\r\n    </div>\r\n    <!-- Single message box -->\r\n    <div id=\"messageBox\" class=\"message connecting\">\r\n      Connecting to the device...\r\n    </div>\r\n    <div class=\"content\">\r\n      <p class=\"state\">Speed</p>\r\n      <div class=\"slidecontainer\">\r\n        <input type=\"range\" min=\"-250\" max=\"250\" value=\"0\" id=\"speedSlider\" />\r\n      </div>\r\n      <p class=\"state\">Direction</p>\r\n      <div class=\"slidecontainer\">\r\n        <input type=\"range\" min=\"-100\" max=\"100\" value=\"0\" id=\"directionSlider\" />\r\n      </div>\r\n      <div id=\"joyDiv\"></div>\r\n      <details style=\"margin-top: 10px\" open>\r\n        <summary>Options</summary>\r\n        <div>\r\n          Auto Drive\r\n          <label class=\"switch\">\r\n            <input type=\"checkbox\" id=\"autoDriveCheckbox\" />\r\n            <span class=\"slider\"></span>\r\n          </label>\r\n        </div>\r\n        <div>\r\n          ARM\r\n          <label class=\"switch\">\r\n            <input type=\"checkbox\" id=\"armCheckbox\" />\r\n            <span class=\"slider\"></span>\r\n          </label>\r\n        </div>\r\n        <div>\r\n          Show power\r\n          <label class=\"switch\">\r\n            <input type=\"checkbox\" id=\"displayPowerDataCheckbox\" />\r\n            <span class=\"slider\"></span>\r\n          </label>\r\n        </div>\r\n      </details>\r\n      <!-- Telemetry Section with Graph -->\r\n      <details style=\"margin-top: 10px\" open>\r\n        <summary>Telemetry</summary>\r\n        <h2>Instant Power Consumption</h2>\r\n        <div class=\"telemetry-container\">\r\n          <div style=\"flex: 1; min-width: 100px\">\r\n            <p>Controller: <span id=\"powerEsp\" class=\"controller\">0</span></p>\r\n            <p id=\"powerEspDetails\"></p>\r\n            <hr style=\"border: 0; height: 1px; background-color: #ccc;\">\r\n            <p>Motors: <span id=\"powerMotors\" class=\"motors\">0</span></p>\r\n            <p id=\"powerMotorsDetails\"></p>\r\n            <hr style=\"border: 0; height: 1px; background-color: #ccc;\">\r\n            <p>Charge: <span id=\"powerCharge\" class=\"charge\">0</span></p>\r\n            <p id=\"powerChargeDetails\"></p>\r\n            <hr style=\"border: 0; height: 1px; background-color: #ccc;\">\r\n            <p>Battery: <span id=\"powerBattery\" class=\"battery\">0</span></p>\r\n          </div>\r\n          <div style=\"flex: 2; min-width: 200px; height: 300px\">\r\n            <canvas id=\"powerChart\"></canvas>\r\n          </div>\r\n        </div>\r\n        <div>\r\n          <h2>Energy Usage</h2>\r\n          <p>\r\n            Controller: <span id=\"energyEsp\" class=\"controller\">0</span> mWh\r\n          </p>\r\n          <p>Motors: <span id=\"energyMotors\" class=\"motors\">0</span> mWh</p>\r\n          <p>Charge: <span id=\"energyCharge\" class=\"charge\">0</span> mWh</p>\r\n          <p>Battery: <span id=\"energyBattery\" class=\"battery\">0</span> mWh</p>\r\n        </div>\r\n        <div>\r\n          <h2>Line Deviation</h2>\r\n          <p>Line Deviation: <span id=\"lineDeviation\">0</span></p>\r\n        </div>\r\n        <div style=\"margin-top: 10px\">\r\n          <button id=\"calibrateButton\" data-calibrate=\"0\" class=\"button\">\r\n            Calibrate Line Sensor\r\n          </button>\r\n        </div>\r\n      </details>\r\n      <details style=\"margin-top: 10px\">\r\n        <summary>Instructions</summary>\r\n        <p>\r\n          Use WASD to control the robot. Use M to enable autodrive or manual mode.\r\n        </p>\r\n      </details>\r\n      <details style=\"margin-top: 10px\">\r\n        <summary>PID Settings</summary>\r\n        <div>\r\n          <label for=\"dirP\">dirP:</label>\r\n          <input type=\"number\" id=\"dirPInput\" step=\"0.001\" />\r\n        </div>\r\n        <div>\r\n          <label for=\"dirI\">dirI:</label>\r\n          <input type=\"number\" id=\"dirIInput\" step=\"0.001\" />\r\n        </div>\r\n        <div>\r\n          <label for=\"dirD\">dirD:</label>\r\n          <input type=\"number\" id=\"dirDInput\" step=\"0.001\" />\r\n        </div>\r\n      </details>\r\n    </div>\r\n    <script>\r\n      const ip = new URLSearchParams(window.location.search).get(\"ip\") || window.location.hostname;\r\n      const gateway = `ws://${ip}/ws`;\r\n      const REFRESH_RATE_IN_MS = 25;\r\n\r\n      let websocket;\r\n      let joy;\r\n      let joyIntervalId;\r\n      let prevX = 0;\r\n      let prevY = 0;\r\n\r\n      // Global variables for chart data\r\n      var powerData = {\r\n        controller: [],\r\n        motors: [],\r\n        charge: [],\r\n        battery: [],\r\n      };\r\n      var labels = [];\r\n      var powerChart;\r\n\r\n      window.addEventListener(\"load\", onLoad);\r\n\r\n      function initWebSocket() {\r\n        console.log(\"Trying to open a WebSocket connection...\", gateway);\r\n        websocket = new WebSocket(gateway);\r\n        websocket.onopen = onOpen;\r\n        websocket.onclose = onClose;\r\n        websocket.onmessage = onMessage;\r\n        websocket.onerror = onError;\r\n        updateMessage(\"Connecting to the device...\", \"connecting\");\r\n      }\r\n\r\n      function updateMessage(text, type) {\r\n        const msgBox = document.getElementById(\"messageBox\");\r\n        msgBox.innerText = text;\r\n        msgBox.className = \"message \" + type;\r\n      }\r\n\r\n      function onOpen(event) {\r\n        console.log(\"Connection opened\");\r\n        updateMessage(\"Connected to the device.\", \"connected\");\r\n        joyIntervalId = setInterval(joystickUpdated, REFRESH_RATE_IN_MS);\r\n      }\r\n\r\n      function onClose(event) {\r\n        clearInterval(joyIntervalId);\r\n        console.log(\"Connection closed\");\r\n        websocket = null;\r\n        updateMessage(\"Connection closed. Reconnecting...\", \"error\");\r\n        setTimeout(initWebSocket, 2000);\r\n      }\r\n\r\n      function onMessage(event) {\r\n        const data = JSON.parse(event.data);\r\n        document.getElementById(\"speedSlider\").value = data.speed;\r\n        document.getElementById(\"directionSlider\").value = data.direction;\r\n        document.getElementById(\"armCheckbox\").checked = data.armState;\r\n        document.getElementById(\"autoDriveCheckbox\").checked = data.autoDrive;\r\n        document.getElementById(\"displayPowerDataCheckbox\").checked = data.displayPowerData;\r\n\r\n        if (document.activeElement.id !== \"dirPInput\") {\r\n          document.getElementById(\"dirPInput\").value = data.dirP;\r\n        }\r\n        if (document.activeElement.id !== \"dirIInput\") {\r\n          document.getElementById(\"dirIInput\").value = data.dirI;\r\n        }\r\n        if (document.activeElement.id !== \"dirDInput\") {\r\n          document.getElementById(\"dirDInput\").value = data.dirD;\r\n        }\r\n\r\n        // Variables to hold computed values in case voltage/current data is missing\r\n        let powerESP = 0, powerMotors = 0, powerCharge = 0, powerBattery = 0;\r\n        if (data.voltage && data.current) {\r\n          // For Controller (ESP)\r\n          let voltageESP = data.voltage.esp;\r\n          let currentESP = data.current.esp;\r\n          powerESP = voltageESP * currentESP;\r\n\r\n          // For Motors\r\n          let voltageMotors = data.voltage.motors;\r\n          let currentMotors = data.current.motors;\r\n          powerMotors = voltageMotors * currentMotors;\r\n\r\n          // For Charge\r\n          let voltageCharge = data.voltage.charge;\r\n          let currentCharge = data.current.charge;\r\n          powerCharge = voltageCharge * currentCharge;\r\n\r\n          // Update telemetry display\r\n          document.getElementById(\"powerEsp\").innerText = powerESP.toFixed(2) + \" mW\";\r\n          document.getElementById(\"powerMotors\").innerText = powerMotors.toFixed(2) + \" mW\";\r\n          document.getElementById(\"powerCharge\").innerText = powerCharge.toFixed(2) + \" mW\";\r\n\r\n          document.getElementById(\"powerEspDetails\").innerText = voltageESP.toFixed(2) + \" V x \" + currentESP.toFixed(2) + \" mA\";\r\n          document.getElementById(\"powerMotorsDetails\").innerText = voltageMotors.toFixed(2) + \" V x \" + currentMotors.toFixed(2) + \" mA\";\r\n          document.getElementById(\"powerChargeDetails\").innerText = voltageCharge.toFixed(2) + \" V x \" + currentCharge.toFixed(2) + \" mA\";\r\n\r\n          // Compute battery power (Charge - Controller - Motors)\r\n          powerBattery = powerCharge - powerESP - powerMotors;\r\n          document.getElementById(\"powerBattery\").innerText = powerBattery.toFixed(2) + \" mW\";\r\n        }\r\n\r\n        // Update chart data arrays (always update regardless of telemetry data)\r\n        if (powerData.controller.length >= 40) {\r\n          powerData.controller.shift();\r\n          powerData.motors.shift();\r\n          powerData.charge.shift();\r\n          powerData.battery.shift();\r\n          labels.shift();\r\n        }\r\n        powerData.controller.push(powerESP);\r\n        powerData.motors.push(powerMotors);\r\n        powerData.charge.push(powerCharge);\r\n        powerData.battery.push(powerBattery);\r\n        labels.push(\"\");\r\n\r\n        if (powerChart) {\r\n          powerChart.data.labels = labels;\r\n          powerChart.data.datasets[0].data = powerData.controller;\r\n          powerChart.data.datasets[1].data = powerData.motors;\r\n          powerChart.data.datasets[2].data = powerData.charge;\r\n          powerChart.data.datasets[3].data = powerData.battery;\r\n          powerChart.update();\r\n        }\r\n\r\n        if (data.energy) {\r\n          let espEnergy = data.energy.esp;\r\n          let motorsEnergy = data.energy.motors;\r\n          let chargeEnergy = data.energy.charge;\r\n          let batteryEnergy = chargeEnergy - espEnergy - motorsEnergy;\r\n          document.getElementById(\"energyEsp\").innerText = espEnergy.toFixed(2);\r\n          document.getElementById(\"energyMotors\").innerText = motorsEnergy.toFixed(2);\r\n          document.getElementById(\"energyCharge\").innerText = chargeEnergy.toFixed(2);\r\n          document.getElementById(\"energyBattery\").innerText = batteryEnergy.toFixed(2);\r\n        }\r\n\r\n        if (data.lineDeviation !== undefined) {\r\n          document.getElementById(\"lineDeviation\").innerText = data.lineDeviation;\r\n        }\r\n      }\r\n\r\n      function onError(event) {\r\n        console.error(\"WebSocket error:\", event);\r\n        updateMessage(\"There are some issues with your connection to the device. Please reload the page.\", \"error\");\r\n      }\r\n\r\n      function sendWebsocketMessage(message) {\r\n        if (websocket && websocket.readyState === WebSocket.OPEN) {\r\n          websocket.send(message);\r\n        }\r\n      }\r\n\r\n      function onLoad(event) {\r\n        initWebSocket();\r\n        initButton();\r\n        joy = new JoyStick(\"joyDiv\");\r\n        joyIntervalId = setInterval(joystickUpdated, REFRESH_RATE_IN_MS);\r\n        initChart();\r\n      }\r\n\r\n      function initButton() {\r\n        document.getElementById(\"speedSlider\").addEventListener(\"input\", debounce(speedUpdated, REFRESH_RATE_IN_MS));\r\n        document.getElementById(\"directionSlider\").addEventListener(\"input\", debounce(directionUpdated, REFRESH_RATE_IN_MS));\r\n        document.getElementById(\"armCheckbox\").addEventListener(\"input\", armUpdated);\r\n        document.getElementById(\"autoDriveCheckbox\").addEventListener(\"input\", autoDriveUpdated);\r\n        document.getElementById(\"dirPInput\").addEventListener(\"input\", pidUpdated);\r\n        document.getElementById(\"dirIInput\").addEventListener(\"input\", pidUpdated);\r\n        document.getElementById(\"dirDInput\").addEventListener(\"input\", pidUpdated);\r\n        document.getElementById(\"displayPowerDataCheckbox\").addEventListener(\"input\", displayPowerDataUpdated);\r\n        document.getElementById(\"calibrateButton\").addEventListener(\"click\", calibrateUpdated);\r\n      }\r\n\r\n      function speedUpdated() {\r\n        const sliderValue = parseInt(document.getElementById(\"speedSlider\").value);\r\n        sendWebsocketMessage(JSON.stringify({ speed: sliderValue }));\r\n      }\r\n\r\n      function directionUpdated() {\r\n        const sliderValue = parseInt(document.getElementById(\"directionSlider\").value);\r\n        sendWebsocketMessage(JSON.stringify({ direction: sliderValue }));\r\n      }\r\n\r\n      function joystickUpdated() {\r\n        const xValue = joy.GetX();\r\n        const yValue = joy.GetY() * 2;\r\n        if (prevX === xValue && prevY === yValue) return;\r\n        prevX = xValue;\r\n        prevY = yValue;\r\n        sendWebsocketMessage(JSON.stringify({ speed: yValue, direction: xValue }));\r\n      }\r\n\r\n      function armUpdated() {\r\n        const checkboxValue = document.getElementById(\"armCheckbox\").checked;\r\n        sendWebsocketMessage(JSON.stringify({ armState: checkboxValue }));\r\n      }\r\n\r\n      function autoDriveUpdated() {\r\n        const checkboxValue = document.getElementById(\"autoDriveCheckbox\").checked;\r\n        if (checkboxValue) {\r\n          sendWebsocketMessage(JSON.stringify({ autoDrive: checkboxValue, speed: 130 }));\r\n        } else {\r\n          sendWebsocketMessage(JSON.stringify({ autoDrive: checkboxValue, speed: 0, direction: 0 }));\r\n        }\r\n      }\r\n\r\n      function displayPowerDataUpdated() {\r\n        const checkboxValue = document.getElementById(\"displayPowerDataCheckbox\").checked;\r\n        sendWebsocketMessage(JSON.stringify({ displayPowerData: checkboxValue }));\r\n      }\r\n\r\n      function pidUpdated() {\r\n        const dirP = document.getElementById(\"dirPInput\").value;\r\n        const dirI = document.getElementById(\"dirIInput\").value;\r\n        const dirD = document.getElementById(\"dirDInput\").value;\r\n        sendWebsocketMessage(JSON.stringify({ dirP, dirI, dirD }));\r\n      }\r\n\r\n      function calibrateUpdated() {\r\n        sendWebsocketMessage(JSON.stringify({ calibrate: 1000 }));\r\n      }\r\n\r\n      var keysPressed = {};\r\n      var autodriveEnabled = false;\r\n\r\n      document.addEventListener(\"keydown\", function (e) {\r\n        keysPressed[e.key.toLowerCase()] = true;\r\n        if (e.key.toLowerCase() === \"m\") {\r\n          autodriveEnabled = !autodriveEnabled;\r\n          if (autodriveEnabled) {\r\n            sendWebsocketMessage(JSON.stringify({ autoDrive: true, speed: 130 }));\r\n          } else {\r\n            sendWebsocketMessage(JSON.stringify({ autoDrive: false, speed: 0, direction: 0 }));\r\n          }\r\n          return;\r\n        }\r\n        updateKeyboardControls();\r\n      });\r\n\r\n      document.addEventListener(\"keyup\", function (e) {\r\n        delete keysPressed[e.key.toLowerCase()];\r\n        if (e.key.toLowerCase() === \"m\" && autodriveEnabled) return;\r\n        updateKeyboardControls();\r\n      });\r\n\r\n      function updateKeyboardControls() {\r\n        let speed = 0, direction = 0;\r\n        if (keysPressed[\"w\"]) speed += 150;\r\n        if (keysPressed[\"s\"]) speed -= 150;\r\n        if (keysPressed[\"a\"]) direction -= 150;\r\n        if (keysPressed[\"d\"]) direction += 150;\r\n        sendWebsocketMessage(JSON.stringify({ speed, direction }));\r\n      }\r\n\r\n      function debounce(callback, wait) {\r\n        let timeoutId = null;\r\n        return function (...args) {\r\n          window.clearTimeout(timeoutId);\r\n          timeoutId = window.setTimeout(() => {\r\n            callback(...args);\r\n          }, wait);\r\n        };\r\n      }\r\n\r\n      function initChart() {\r\n        var ctx = document.getElementById(\"powerChart\").getContext(\"2d\");\r\n        powerChart = new Chart(ctx, {\r\n          type: \"line\",\r\n          data: {\r\n            labels: labels,\r\n            datasets: [\r\n              {\r\n                label: \"Controller\",\r\n                data: powerData.controller,\r\n                borderColor: \"blue\",\r\n                fill: false,\r\n              },\r\n              {\r\n                label: \"Motors\",\r\n                data: powerData.motors,\r\n                borderColor: \"goldenrod\",\r\n                fill: false,\r\n              },\r\n              {\r\n                label: \"Charge\",\r\n                data: powerData.charge,\r\n                borderColor: \"green\",\r\n                fill: false,\r\n              },\r\n              {\r\n                label: \"Battery\",\r\n                data: powerData.battery,\r\n                borderColor: \"purple\",\r\n                fill: false,\r\n              },\r\n            ],\r\n          },\r\n          options: {\r\n            responsive: true,\r\n            maintainAspectRatio: false,\r\n            scales: {\r\n              x: { display: false },\r\n              y: { beginAtZero: true },\r\n            },\r\n            plugins: {\r\n              legend: {\r\n                display: true,\r\n                position: \"bottom\",\r\n              },\r\n            },\r\n          },\r\n        });\r\n      }\r\n    </script>\r\n  </body>\r\n</html>\r\n";

void setup() {
  Serial.begin(115200);
  // Hello, we are alive. Show led flashing
  rgbLedWrite(RGB_BUILTIN, 100, 0, 0);  //red
  delay(1000);
  rgbLedWrite(RGB_BUILTIN, 0, 0, 100);  //blue
  delay(1000);
  rgbLedWrite(RGB_BUILTIN, 0, 100, 0);  //green

  // MOTORS
  ledcAttach(PIN_ENA_LEFT, 1000, 8);
  ledcAttach(PIN_ENA_RIGHT, 1000, 8);
  pinMode(PIN_DIR_1_RIGHT, OUTPUT);
  pinMode(PIN_DIR_2_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_LEFT, OUTPUT);
  pinMode(PIN_DIR_2_LEFT, OUTPUT);

  // LINE SENSORS
  analogReadResolution(10);  // by default, esp has 12 bits analogReads but qtr library assumes only ranges between 0 and 1023. Setting the resolutoin to 10 bits should solve this
  qtr.setTypeAnalog();
  qtr.setSensorPins(sensorPins, SENSOR_COUNT);
  qtr.calibrate();  // we want to init the min and max from qtr, so run calibration once
  // CALIBRATE LINE - 1000 passes
  state.calibrate = 1000;

  // DISPLAY
  Wire.begin(SDA_I2C, SCL_I2C);
  if (!display.begin(DISPLAY_ADDRESS, 0x3C)) {
    for (;;)
      ;
  }
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.clearDisplay();
  display.setCursor(0, 0);
  display.print("Display");
  display.display();

  // CURRENT SENSOR
  if (!ina3221.begin(INA3221_ADDRESS, &Wire)) {  // can use other I2C addresses or buses
    display.print("INA3221 err");
    display.display();
    Serial.println("Failed to find INA3221 chip");
    while (1)
      delay(10);
  }
  ina3221.setAveragingMode(INA3221_AVG_16_SAMPLES);
  for (uint8_t i = 0; i < 3; i++) {      // Set shunt resistances for all channels to 0.1 ohms (R100 resistor)
    ina3221.setShuntResistance(i, 0.1);  // See https://done.land/components/power/measuringcurrent/viashunt/ina3221/#setting-maximum-current
  }

  // SWITCHES
  pinMode(PIN_RETRACTED_SW, INPUT_PULLUP);
  pinMode(PIN_EXTENDED_SW, INPUT_PULLUP);

  //SERVO
  pinMode(PIN_SERVO, OUTPUT);
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  servo.setPeriodHertz(50);             // standard 50 hz servo
  servo.attach(PIN_SERVO, 1000, 2000);  // attaches the servo on pin 18 to the servo object
  servo.write(90);

  if (digitalRead(PIN_RETRACTED_SW) == LOW) {
    state.servoState = RETRACTED;
  }
  if (digitalRead(PIN_EXTENDED_SW) == LOW) {
    state.servoState = EXTENDED;
  }
  attachInterrupt(digitalPinToInterrupt(PIN_RETRACTED_SW), retractedSwitchISR, FALLING);
  attachInterrupt(digitalPinToInterrupt(PIN_EXTENDED_SW), extendedSwitchISR, FALLING);

  // PID
  pidDir = new ArduPID();
  pidDir->begin(&pidState.dirInput, &pidState.dirOutput, &pidState.dirSetpoint, pidState.dirP, pidState.dirI, pidState.dirD);
  pidDir->setDirection(BACKWARD);
  pidDir->setOutputLimits(-MAX_DIRECTION_AUTO_DRIVE, MAX_DIRECTION_AUTO_DRIVE);

  // WIFI
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
    display.clearDisplay();

    display.print("WiFi");
    display.display();
  }
  Serial.println(WiFi.localIP());
  // Show the ip address on display
  display.setCursor(0, 16);
  display.clearDisplay();
  display.setTextSize(2);
  display.print(WiFi.localIP());
  display.display();
  delay(2000);

  // WEBSERVER + WEBSOCKET
  initWebSocket();
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/html", index_html);
  });
  server.begin();

  // TICKERS
  notifyClientsTick.start();
  updatePidAndMotorStateBasedOnLineReadingsTick.start();
  // showOnDisplayTick.start(); // AFTER calibration, this will be started automatically
  measureCurrentTick.start();
  runCalibrationTick.start();
  // END
}
