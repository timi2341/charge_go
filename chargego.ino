// Import required libraries
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include <Adafruit_SSD1306.h>
#include <TickTwo.h>
#include <ArduPID.h>

//////////////////////////////////////////////////////////////////////
//            PINS
#define RGB_BUILTIN 21

// PIN DEFINITIONS
// Read data from Arduino
#define RXD1 1
#define TXD1 2

#define PIN_RETRACTED_SW 5
#define PIN_EXTENDED_SW 6

#define PIN_ENA_LEFT 7
#define PIN_DIR_1_LEFT 8
#define PIN_DIR_2_LEFT 9
#define PIN_DIR_1_RIGHT 10
#define PIN_DIR_2_RIGHT 11
#define PIN_ENA_RIGHT 12

#define PIN_SERVO 13

//////////////////////////////////////////////////////////////////////
//            SETUP OBJECTS
// SERVO
Servo myservo;

// MOTOR
ArduPID pidDir;


//////////////////////////////////////////////////////////////////////
//            NETWORK & WEBSERVER
const char *ssid = "Flappy2.4";
const char *password = "cocacola";

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

//////////////////////////////////////////////////////////////////////
//            ROBOT STATE
class RobotState {
public:
  int speedValue = 0;
  int directionValue = 0;
  bool armState = false;
  bool autoDrive = false;
  int lineCalibrationAverage = 0;
  int lineDeviation = 0;
};
RobotState state;

class PIDState {
public:
  double dirSetpoint = 0;
  double dirInput = 0;
  double dirOutput = 0;
  double const dirP = 0.3;//0.25 seems ok
  double const dirI = 0;
  double const dirD = 5;//100 is too much

  // Constructor with default values
  PIDState() {
  }
};
PIDState pidState;

//////////////////////////////////////////////////////////////////////
//            TICKERS
void notifyClients();
TickTwo notifyClientsTick(notifyClients, 250);

void setMotorsSpeedBasedOnState();
TickTwo setMotorsSpeedBasedOnStateTick(setMotorsSpeedBasedOnState, 25);

void updatePid();
TickTwo updatePidTick(updatePid, 50);

void readLineSensor();
TickTwo readLineSensorTick(readLineSensor, 15);

//////////////////////////////////////////////////////////////////////
//            WEBSOCKET
String getCurrentJSONState() {
  StaticJsonDocument<200> doc;
  doc["speed"] = state.speedValue;
  doc["direction"] = state.directionValue;
  doc["arm"] = state.armState;
  doc["autoDrive"] = state.autoDrive;
  doc["dirInput"] = pidState.dirInput;
  doc["dirOutput"] = pidState.dirOutput;
  doc["lineCalibrationAverage"] = state.lineCalibrationAverage;
  doc["lineDeviation"] = state.lineDeviation;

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

    if (doc.containsKey("action")) {
      String action = doc["action"].as<String>();

      if (action == "setSpeed" && doc.containsKey("speed")) {
        state.speedValue = doc["speed"];
        // Serial.printf("Updated speed: %d\n", state.speedValue);
      } else if (action == "setDirection" && doc.containsKey("direction")) {
        state.directionValue = doc["direction"];
        // Serial.printf("Updated direction: %d\n", state.directionValue);
      } else if (action == "setArm" && doc.containsKey("value")) {
        state.armState = doc["value"];
        // Serial.printf("Arm state changed: %s\n", state.armState ? "ON" : "OFF");
      } else if (action == "setAutoDrive" && doc.containsKey("value")) {
        state.autoDrive = doc["value"];
        // Serial.printf("AutoDrive state changed: %s\n", state.autoDrive ? "ON" : "OFF");
      }
    }
  }
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
             void *arg, uint8_t *data, size_t len) {
  StaticJsonDocument<200> doc;
  String jsonString;
  switch (type) {
    case WS_EVT_CONNECT:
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
  // analogWrite(enPin, abs(speed));
  ledcWrite(enPin, abs(speed));
}

void setMotorsSpeedBasedOnState() {
  // revert direction if speed is back
  int stateDirection = state.directionValue;
  // if (abs(state.speedValue) < 100) {
  //   stateDirection = state.directionValue * 2;
  // } else if (abs(state.speedValue) < 170) {
  //   stateDirection = state.directionValue;
  // } else {
  //   stateDirection = state.directionValue / 2;
  // }

  int dirAdjustedForSpeedDirection = (state.speedValue > 0 ? stateDirection : -stateDirection) / 2;
  int leftMotorValue = state.speedValue + dirAdjustedForSpeedDirection;
  int rightMotorValue = state.speedValue - dirAdjustedForSpeedDirection;

  setMotorSpeed(leftMotorValue, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(rightMotorValue, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
}

//////////////////////////////////////////////////////////////////////
//            LINE FOLLOWING CODE

void readLineSensor() {
  if (Serial1.available()) {
    String data = Serial1.readStringUntil('\n');
    state.lineDeviation = data.toInt();
  }
}

//////////////////////////////////////////////////////////////////////
//            PID CODE
void updatePid() {
  //input
  pidState.dirInput = state.lineDeviation;

  pidDir.compute();
  // pidDir.debug(&Serial, "myController");

  //output
  if (state.autoDrive) {
    state.directionValue = pidState.dirOutput;
  }
}
//////////////////////////////////////////////////////////////////////
//            LOOP
void loop() {
  ws.cleanupClients();

  notifyClientsTick.update();
  setMotorsSpeedBasedOnStateTick.update();
  updatePidTick.update();
  readLineSensorTick.update();


  if (!state.armState) {
    neopixelWrite(RGB_BUILTIN, RGB_BRIGHTNESS, 0, 0);  //red
  } else {
    neopixelWrite(RGB_BUILTIN, 0, 0, 0);
  }
}

//////////////////////////////////////////////////////////////////////
//            SETUP WEBSERVER + WIFI + MOTORS
const char index_html[] PROGMEM = "<!DOCTYPE html>\r\n<html>\r\n  <head>\r\n    <title>Charge & Go</title>\r\n    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\" />\r\n    <link rel=\"icon\" href=\"data:,\" />\r\n    <style>\r\n      html {\r\n        font-family: Arial, Helvetica, sans-serif;\r\n        text-align: center;\r\n      }\r\n      h1 {\r\n        font-size: 1.8rem;\r\n        color: white;\r\n      }\r\n      h2 {\r\n        font-size: 1.5rem;\r\n        font-weight: bold;\r\n        color: #143642;\r\n      }\r\n      .topnav {\r\n        overflow: hidden;\r\n        background-color: #143642;\r\n      }\r\n      body {\r\n        margin: 0;\r\n      }\r\n      .content {\r\n        padding: 30px;\r\n        max-width: 600px;\r\n        margin: 0 auto;\r\n      }\r\n      .card {\r\n        background-color: #f8f7f9;\r\n        box-shadow: 2px 2px 12px 1px rgba(140, 140, 140, 0.5);\r\n        padding-top: 10px;\r\n        padding-bottom: 20px;\r\n      }\r\n      .button {\r\n        padding: 15px 50px;\r\n        font-size: 24px;\r\n        text-align: center;\r\n        outline: none;\r\n        color: #fff;\r\n        background-color: #0f8b8d;\r\n        border: none;\r\n        border-radius: 5px;\r\n        -webkit-touch-callout: none;\r\n        -webkit-user-select: none;\r\n        -khtml-user-select: none;\r\n        -moz-user-select: none;\r\n        -ms-user-select: none;\r\n        user-select: none;\r\n        -webkit-tap-highlight-color: rgba(0, 0, 0, 0);\r\n      }\r\n      .button:active {\r\n        background-color: #0f8b8d;\r\n        box-shadow: 2 2px #cdcdcd;\r\n        transform: translateY(2px);\r\n      }\r\n      .state {\r\n        font-size: 1.5rem;\r\n        color: #8c8c8c;\r\n        font-weight: bold;\r\n      }\r\n      .switch {\r\n        position: relative;\r\n        display: inline-block;\r\n        width: 50px;\r\n        height: 24px;\r\n      }\r\n      .switch input {\r\n        display: none;\r\n      }\r\n      .slider {\r\n        position: absolute;\r\n        cursor: pointer;\r\n        inset: 0;\r\n        background: #ccc;\r\n        border-radius: 24px;\r\n        transition: 0.3s;\r\n      }\r\n      .slider::before {\r\n        content: \"\";\r\n        position: absolute;\r\n        width: 18px;\r\n        height: 18px;\r\n        left: 3px;\r\n        bottom: 3px;\r\n        background: #fff;\r\n        border-radius: 50%;\r\n        transition: 0.3s;\r\n      }\r\n      input:checked + .slider {\r\n        background: #2196f3;\r\n      }\r\n      input:checked + .slider::before {\r\n        transform: translateX(26px);\r\n      }\r\n      .message {\r\n        padding: 10px;\r\n        margin: 10px auto;\r\n        border-radius: 4px;\r\n        display: none; /* Hidden by default */\r\n        max-width: 600px;\r\n      }\r\n      .error-message {\r\n        background-color: #ffebee;\r\n        color: #c62828;\r\n        border: 1px solid #ef9a9a;\r\n      }\r\n      .connecting-message {\r\n        background-color: #e3f2fd;\r\n        color: #1565c0;\r\n        border: 1px solid #90caf9;\r\n      }\r\n      .connected-message {\r\n        background-color: #e8f5e9;\r\n        color: #2e7d32;\r\n        border: 1px solid #a5d6a7;\r\n      }\r\n    </style>\r\n    <script src=\"https://bobboteck.github.io/joy/joy.js\"></script>\r\n  </head>\r\n  <body>\r\n    <div class=\"topnav\">\r\n      <h1>Charge & Go</h1>\r\n    </div>\r\n    <div id=\"errorMessage\" class=\"message error-message\">\r\n      There are some issues with your connection to the device. Please reload\r\n      the page.\r\n    </div>\r\n    <div id=\"connectingMessage\" class=\"message connecting-message\">\r\n      Connecting to the device...\r\n    </div>\r\n    <div id=\"connectedMessage\" class=\"message connected-message\">\r\n      Connected to the device.\r\n    </div>\r\n    <div class=\"content\">\r\n      <div class=\"card\">\r\n        <h2>Output - GPIO 2</h2>\r\n        <p class=\"state\">Speed</p>\r\n        <div class=\"slidecontainer\">\r\n          <input type=\"range\" min=\"-250\" max=\"250\" value=\"0\" id=\"speedSlider\" />\r\n        </div>\r\n        <p class=\"state\">Direction</p>\r\n        <div class=\"slidecontainer\">\r\n          <input\r\n            type=\"range\"\r\n            min=\"-100\"\r\n            max=\"100\"\r\n            value=\"0\"\r\n            id=\"directionSlider\"\r\n          />\r\n        </div>\r\n        <p class=\"state\">Auto Drive</p>\r\n        <div>\r\n          Enable auto Drive\r\n          <label class=\"switch\">\r\n            <input type=\"checkbox\" id=\"autoDriveCheckbox\" />\r\n            <span class=\"slider\"></span>\r\n          </label>\r\n        </div>\r\n        <p class=\"state\">ARM</p>\r\n        <div>\r\n          Extend arm\r\n          <label class=\"switch\">\r\n            <input type=\"checkbox\" id=\"armCheckbox\" />\r\n            <span class=\"slider\"></span>\r\n          </label>\r\n        </div>\r\n        <p class=\"state\">Control</p>\r\n        <div\r\n          id=\"joyDiv\"\r\n          style=\"width: 200px; height: 200px; margin-bottom: 20px\"\r\n        ></div>\r\n      </div>\r\n    </div>\r\n    <script>\r\n      // const gateway = `ws://${window.location.hostname}/ws`;\r\n      const gateway = `ws://192.168.0.183/ws`;\r\n      const REFRESH_RATE_IN_MS = 25;\r\n\r\n      let websocket;\r\n      let joy;\r\n      let joyIntervalId;\r\n      let prevX = 0;\r\n      let prevY = 0;\r\n\r\n      window.addEventListener(\"load\", onLoad);\r\n\r\n      function initWebSocket() {\r\n        console.log(\"Trying to open a WebSocket connection...\");\r\n        websocket = new WebSocket(gateway);\r\n        websocket.onopen = onOpen;\r\n        websocket.onclose = onClose;\r\n        websocket.onmessage = onMessage;\r\n        websocket.onerror = onError;\r\n        document.getElementById(\"connectingMessage\").style.display = \"block\";\r\n      }\r\n\r\n      function onOpen(event) {\r\n        console.log(\"Connection opened\");\r\n        document.getElementById(\"errorMessage\").style.display = \"none\";\r\n        document.getElementById(\"connectingMessage\").style.display = \"none\";\r\n        document.getElementById(\"connectedMessage\").style.display = \"block\";\r\n      }\r\n\r\n      function onClose(event) {\r\n        clearInterval(joyIntervalId);\r\n        console.log(\"Connection closed\");\r\n        websocket = null;\r\n        setTimeout(initWebSocket, 2000);\r\n      }\r\n\r\n      function onMessage(event) {\r\n        const data = JSON.parse(event.data);\r\n        document.getElementById(\"speedSlider\").value = data.speed;\r\n        document.getElementById(\"directionSlider\").value = data.direction;\r\n        document.getElementById(\"armCheckbox\").checked = data.arm;\r\n        document.getElementById(\"autoDriveCheckbox\").checked = data.autoDrive;\r\n      }\r\n\r\n      function onLoad(event) {\r\n        initWebSocket();\r\n        initButton();\r\n        joy = new JoyStick(\"joyDiv\");\r\n        joyIntervalId = setInterval(joystickUpdated, REFRESH_RATE_IN_MS);\r\n      }\r\n\r\n      function onError(event) {\r\n        console.error(\"WebSocket error:\", event);\r\n        document.getElementById(\"errorMessage\").style.display = \"block\";\r\n      }\r\n\r\n      function sendWebsocketMessage(message) {\r\n        if (websocket && websocket.readyState === WebSocket.OPEN) {\r\n          websocket.send(message);\r\n        }\r\n      }\r\n\r\n      function initButton() {\r\n        document\r\n          .getElementById(\"speedSlider\")\r\n          .addEventListener(\r\n            \"input\",\r\n            debounce(speedUpdated, REFRESH_RATE_IN_MS)\r\n          );\r\n        document\r\n          .getElementById(\"directionSlider\")\r\n          .addEventListener(\r\n            \"input\",\r\n            debounce(directionUpdated, REFRESH_RATE_IN_MS)\r\n          );\r\n        document\r\n          .getElementById(\"armCheckbox\")\r\n          .addEventListener(\"input\", armUpdated);\r\n        document\r\n          .getElementById(\"autoDriveCheckbox\")\r\n          .addEventListener(\"input\", armUpdated);\r\n      }\r\n\r\n      function speedUpdated() {\r\n        const sliderValue = parseInt(\r\n          document.getElementById(\"speedSlider\").value\r\n        );\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setSpeed\", speed: sliderValue })\r\n        );\r\n      }\r\n\r\n      function directionUpdated() {\r\n        const sliderValue = parseInt(\r\n          document.getElementById(\"directionSlider\").value\r\n        );\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setDirection\", direction: sliderValue })\r\n        );\r\n      }\r\n\r\n      function joystickUpdated() {\r\n        const xValue = joy.GetX();\r\n        const yValue = joy.GetY() * 2;\r\n\r\n        if (prevX == xValue && prevY == yValue) {\r\n          return;\r\n        }\r\n\r\n        prevX = xValue;\r\n        prevY = yValue;\r\n\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setDirection\", direction: xValue })\r\n        );\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setSpeed\", speed: yValue })\r\n        );\r\n      }\r\n\r\n      function armUpdated() {\r\n        const checkboxValue = document.getElementById(\"armCheckbox\").checked;\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setArm\", value: checkboxValue })\r\n        );\r\n      }\r\n\r\n      function armUpdated() {\r\n        const checkboxValue =\r\n          document.getElementById(\"autoDriveCheckbox\").checked;\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setAutoDrive\", value: checkboxValue })\r\n        );\r\n      }\r\n\r\n      function debounce(callback, wait) {\r\n        let timeoutId = null;\r\n        return function (...args) {\r\n          window.clearTimeout(timeoutId);\r\n          timeoutId = window.setTimeout(() => {\r\n            callback(...args);\r\n          }, wait);\r\n        };\r\n      }\r\n    </script>\r\n  </body>\r\n</html>\r\n";

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200, SERIAL_8N1, RXD1, TXD1);

  // Hello, we are alive. Show led flashing
  rgbLedWrite(RGB_BUILTIN, 100, 0, 0);  //red
  delay(1000);
  rgbLedWrite(RGB_BUILTIN, 0, 0, 100);  //blue
  delay(1000);
  rgbLedWrite(RGB_BUILTIN, 0, 100, 0);  //green

  // MOTORS
  ledcAttach(PIN_ENA_LEFT, 20000, 8);
  ledcAttach(PIN_ENA_RIGHT, 20000, 8);
  pinMode(PIN_DIR_1_RIGHT, OUTPUT);
  pinMode(PIN_DIR_2_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_LEFT, OUTPUT);
  pinMode(PIN_DIR_2_LEFT, OUTPUT);

  // SWITCHES
  pinMode(PIN_RETRACTED_SW, INPUT_PULLUP);
  pinMode(PIN_EXTENDED_SW, INPUT_PULLUP);


  // PID
  pidDir.begin(&pidState.dirInput, &pidState.dirOutput, &pidState.dirSetpoint, pidState.dirP, pidState.dirI, pidState.dirD);
  pidDir.setOutputLimits(-200, 200);

  //SERVO
  pinMode(PIN_SERVO, OUTPUT);
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  myservo.setPeriodHertz(50);             // standard 50 hz servo
  myservo.attach(PIN_SERVO, 1000, 2000);  // attaches the servo on pin 18 to the servo object

  //servo starts moving
  myservo.write(90);


  // WIFI
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }
  Serial.println(WiFi.localIP());

  // WEBSERVER + WEBSOCKET
  initWebSocket();
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/html", index_html);
  });
  server.begin();

  // TICKERS
  notifyClientsTick.start();
  setMotorsSpeedBasedOnStateTick.start();
  updatePidTick.start();
  readLineSensorTick.start();
  // END
}
