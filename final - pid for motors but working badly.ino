// Import required libraries
#ifdef ESP32
#include <WiFi.h>
#include <AsyncTCP.h>
#else
#include <ESP8266WiFi.h>
#include <ESPAsyncTCP.h>
#endif
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include <NewPing.h>
#include <TickTwo.h>
#include <ArduPID.h>

//////////////////////////////////////////////////////////////////////
//            PINS
#define RGB_BUILTIN 21

// PIN DEFINITIONS
#define PIN_ULTRASONIC_TRIGGER 1
#define PIN_ULTRASONIC_ECHO 2

#define PIN_ENCODER_LEFT 3
#define PIN_ENCODER_RIGHT 4

#define PIN_ENA_LEFT 5
#define PIN_ENA_RIGHT 6
#define PIN_DIR_1_RIGHT 7
#define PIN_DIR_2_RIGHT 8
#define PIN_DIR_1_LEFT 9
#define PIN_DIR_2_LEFT 10

#define PIN_DSPL_SDA 11
#define PIN_DSPL_SCL 12

#define PIN_SERVO 13

//////////////////////////////////////////////////////////////////////
//            SETUP OBJECTS
// ULTRASONIC
#define MAX_DISTANCE 50  // max distance in cm
NewPing sonar(PIN_ULTRASONIC_TRIGGER, PIN_ULTRASONIC_ECHO, MAX_DISTANCE);

// DISPLAY
#define SCREEN_WIDTH 128     // OLED display width, in pixels
#define SCREEN_HEIGHT 64     // OLED display height, in pixels
#define SCREEN_ADDRESS 0x3C  ///< See datasheet for Address; 0x3D for 128x64, 0x3C for 128x32
#define OLED_RESET -1        // Reset pin # (or -1 if sharing Arduino reset pin)
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// SERVO
Servo myservo;

// MOTOR
// Set the number of ticks per revolution of the wheel
#define TICKS_PER_REVOLUTION 20

unsigned long pulseCountLeft = 0;
unsigned long prevPulseCountLeft = 0;
unsigned long pulseCountLeftTimestamp = 0;
unsigned long pulseCountRight = 0;
unsigned long prevPulseCountRight = 0;
unsigned long pulseCountRightTimestamp = 0;

ArduPID pidLeft;
ArduPID pidRight;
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
  int speedValue;
  int directionValue;
  bool armState;
  int wallDistance;
  int wallDistanceMs;
  bool autoDrive;

  // Constructor with default values
  RobotState() {
    speedValue = 170;
    directionValue = 0;  // Default center position
    armState = false;
    wallDistance = 0;
    wallDistanceMs = 0;
    autoDrive = false;
  }
};
RobotState state;

class PIDState {
public:
  double leftSetpoint = 0;
  double leftInput = 0;
  double leftOutput = 0;
  double const leftP = 0.6;
  double const leftI = 0.001;
  double const leftD = 0.00001;

  double rightSetpoint = 0;
  double rightInput = 0;
  double rightOutput = 0;
  double const rightP = 0.6;
  double const rightI = 0.001;
  double const rightD = 0.00001;

  double dirSetpoint = 0.5;
  double dirInput = 0;
  double dirOutput = 0;
  double const dirP = 0.5;//~0.5 seems to work best,0.45 seems even better
  double const dirI = 0.00001;
  double const dirD = 500;

  // Constructor with default values
  PIDState() {
  }
};
PIDState pidState;

//////////////////////////////////////////////////////////////////////
//            TICKERS
void updateDistanceFromUltrasonic();
TickTwo updateDistanceFromUltrasonicTick(updateDistanceFromUltrasonic, 100);

void notifyClients();
TickTwo notifyClientsTick(notifyClients, 250);

void setMotorsSpeedBasedOnState();
TickTwo setMotorsSpeedBasedOnStateTick(setMotorsSpeedBasedOnState, 25);

void showSpeed();
TickTwo showSpeedTick(showSpeed, 100);

void updatePid();
TickTwo updatePidTick(updatePid, 50);

//////////////////////////////////////////////////////////////////////
//            WEBSOCKET

String getCurrentJSONState() {
  StaticJsonDocument<200> doc;
  doc["speed"] = state.speedValue;
  doc["direction"] = state.directionValue;
  doc["arm"] = state.armState;
  doc["wallDistance"] = state.wallDistance;
  doc["wallDistanceMs"] = state.wallDistanceMs;
  doc["autoDrive"] = state.autoDrive;
  doc["dirInput"] = pidState.dirInput;
  doc["dirOutput"] = pidState.dirOutput;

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
    Serial.printf("WebSocket received data: '%s'\n", (char *)data);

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
        Serial.printf("Updated speed: %d\n", state.speedValue);
      } else if (action == "setDirection" && doc.containsKey("direction")) {
        state.directionValue = doc["direction"];
        Serial.printf("Updated direction: %d\n", state.directionValue);
      } else if (action == "setArm" && doc.containsKey("value")) {
        state.armState = doc["value"];
        Serial.printf("Arm state changed: %s\n", state.armState ? "ON" : "OFF");
      } else if (action == "setAutoDrive" && doc.containsKey("value")) {
        state.autoDrive = doc["value"];
        Serial.printf("AutoDrive state changed: %s\n", state.autoDrive ? "ON" : "OFF");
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
//            TICKS IMPLEMENTATION
void updateDistanceFromUltrasonic() {
  state.wallDistanceMs = sonar.ping();
  state.wallDistance = state.wallDistanceMs / 57;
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
  int direction = (state.speedValue > 0 ? state.directionValue : -state.directionValue) / 2;
  int leftMotorValue = state.speedValue + direction;
  int rightMotorValue = state.speedValue - direction;

  setMotorSpeed(leftMotorValue, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  setMotorSpeed(rightMotorValue, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);
}

//////////////////////////////////////////////////////////////////////
//            ENCODER CODE
void IRAM_ATTR encoderInterruptLeft() {
  unsigned long currentTime = millis();
  if (currentTime - pulseCountLeftTimestamp > 5) {
    pulseCountLeftTimestamp = currentTime;
    pulseCountLeft++;
  }
}
void IRAM_ATTR encoderInterruptRight() {
  unsigned long currentTime = millis();
  if (currentTime - pulseCountRightTimestamp > 5) {
    pulseCountRightTimestamp = currentTime;
    pulseCountRight++;
  }
}
void populateSpeed(unsigned long *left, unsigned long *right) {
  *left = pulseCountLeft - prevPulseCountLeft;
  *right = pulseCountRight - prevPulseCountRight;

  prevPulseCountLeft = pulseCountLeft;
  prevPulseCountRight = pulseCountRight;
}
void showSpeed() {
  // unsigned long leftTicksSinceLastTime, rightTicksSinceLastTime;
  // populateSpeed(&leftTicksSinceLastTime, &rightTicksSinceLastTime);

  // Serial.print("Left speed ");
  // Serial.print(leftTicksSinceLastTime);
  // Serial.print("\tRight speed ");
  // Serial.println(rightTicksSinceLastTime);
}

//////////////////////////////////////////////////////////////////////
//            PID CODE
void updatePid() {
  // // input
  // unsigned long leftTicksSinceLastTime, rightTicksSinceLastTime;
  // populateSpeed(&leftTicksSinceLastTime, &rightTicksSinceLastTime);

  // // setpoint
  // int direction = (state.speedValue > 0 ? state.directionValue : -state.directionValue) / 2;
  // int leftMotorValue = state.speedValue + direction;
  // int rightMotorValue = state.speedValue - direction;

  // pidState.leftSetpoint=leftMotorValue/255.0;
  // pidState.rightSetpoint=rightMotorValue/255.0;

  // pidState.leftInput=leftTicksSinceLastTime/12.0;
  // pidState.rightInput=rightTicksSinceLastTime/12.0;

  // pidLeft.compute();
  // pidRight.compute();

  // // output
  // int leftMotorOutput=pidState.leftOutput * 255;
  // int rightMotorOutput=pidState.rightOutput * 255;
  // setMotorSpeed(leftMotorOutput, PIN_ENA_LEFT, PIN_DIR_1_LEFT, PIN_DIR_2_LEFT);
  // setMotorSpeed(rightMotorOutput, PIN_ENA_RIGHT, PIN_DIR_1_RIGHT, PIN_DIR_2_RIGHT);

  // // pidLeft.debug(&Serial, "myController", PRINT_INPUT    | // Can include or comment out any of these terms to print
  // //                                             PRINT_OUTPUT   | // in the Serial plotter
  // //                                             PRINT_SETPOINT |
  // //                                             PRINT_BIAS     |
  // //                                             PRINT_P        |
  // //                                             PRINT_I        |
  // //                                             PRINT_D);

  // Serial.print("Left speed ");
  // Serial.print(leftTicksSinceLastTime);
  // Serial.print("\tRight speed ");
  // Serial.print(rightTicksSinceLastTime);
  // Serial.print("\tSET speed ");
  // Serial.print((int)leftMotorOutput);
  // Serial.print("\tSET right ");
  // Serial.println((int)rightMotorOutput);

  //input
  pidState.dirInput = state.wallDistanceMs == 0 ? 1 : state.wallDistanceMs / 2000.0;
  pidDir.compute();
  pidDir.debug(&Serial, "myController");

  //output
  state.directionValue = -pidState.dirOutput * 40;
}
//////////////////////////////////////////////////////////////////////
//            LOOP
void loop() {
  ws.cleanupClients();

  updateDistanceFromUltrasonicTick.update();
  notifyClientsTick.update();
  setMotorsSpeedBasedOnStateTick.update();
  showSpeedTick.update();
  updatePidTick.update();

#ifdef ESP32
  if (!state.armState) {
    neopixelWrite(RGB_BUILTIN, RGB_BRIGHTNESS, 0, 0);  //red
  } else {
    neopixelWrite(RGB_BUILTIN, 0, 0, 0);  //red
  }
#else
  digitalWrite(RGB_BUILTIN, state.armState ? LOW : HIGH);
#endif
}

//////////////////////////////////////////////////////////////////////
//            SETUP WEBSERVER + WIFI + MOTORS
const char index_html[] PROGMEM = "<!DOCTYPE html>\r\n<html>\r\n  <head>\r\n    <title>Charge & Go</title>\r\n    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\" />\r\n    <link rel=\"icon\" href=\"data:,\" />\r\n    <style>\r\n      html {\r\n        font-family: Arial, Helvetica, sans-serif;\r\n        text-align: center;\r\n      }\r\n      h1 {\r\n        font-size: 1.8rem;\r\n        color: white;\r\n      }\r\n      h2 {\r\n        font-size: 1.5rem;\r\n        font-weight: bold;\r\n        color: #143642;\r\n      }\r\n      .topnav {\r\n        overflow: hidden;\r\n        background-color: #143642;\r\n      }\r\n      body {\r\n        margin: 0;\r\n      }\r\n      .content {\r\n        padding: 30px;\r\n        max-width: 600px;\r\n        margin: 0 auto;\r\n      }\r\n      .card {\r\n        background-color: #f8f7f9;\r\n        box-shadow: 2px 2px 12px 1px rgba(140, 140, 140, 0.5);\r\n        padding-top: 10px;\r\n        padding-bottom: 20px;\r\n      }\r\n      .button {\r\n        padding: 15px 50px;\r\n        font-size: 24px;\r\n        text-align: center;\r\n        outline: none;\r\n        color: #fff;\r\n        background-color: #0f8b8d;\r\n        border: none;\r\n        border-radius: 5px;\r\n        -webkit-touch-callout: none;\r\n        -webkit-user-select: none;\r\n        -khtml-user-select: none;\r\n        -moz-user-select: none;\r\n        -ms-user-select: none;\r\n        user-select: none;\r\n        -webkit-tap-highlight-color: rgba(0, 0, 0, 0);\r\n      }\r\n      .button:active {\r\n        background-color: #0f8b8d;\r\n        box-shadow: 2 2px #cdcdcd;\r\n        transform: translateY(2px);\r\n      }\r\n      .state {\r\n        font-size: 1.5rem;\r\n        color: #8c8c8c;\r\n        font-weight: bold;\r\n      }\r\n      .switch {\r\n        position: relative;\r\n        display: inline-block;\r\n        width: 50px;\r\n        height: 24px;\r\n      }\r\n      .switch input {\r\n        display: none;\r\n      }\r\n      .slider {\r\n        position: absolute;\r\n        cursor: pointer;\r\n        inset: 0;\r\n        background: #ccc;\r\n        border-radius: 24px;\r\n        transition: 0.3s;\r\n      }\r\n      .slider::before {\r\n        content: \"\";\r\n        position: absolute;\r\n        width: 18px;\r\n        height: 18px;\r\n        left: 3px;\r\n        bottom: 3px;\r\n        background: #fff;\r\n        border-radius: 50%;\r\n        transition: 0.3s;\r\n      }\r\n      input:checked + .slider {\r\n        background: #2196f3;\r\n      }\r\n      input:checked + .slider::before {\r\n        transform: translateX(26px);\r\n      }\r\n      .message {\r\n        padding: 10px;\r\n        margin: 10px auto;\r\n        border-radius: 4px;\r\n        display: none; /* Hidden by default */\r\n        max-width: 600px;\r\n      }\r\n      .error-message {\r\n        background-color: #ffebee;\r\n        color: #c62828;\r\n        border: 1px solid #ef9a9a;\r\n      }\r\n      .connecting-message {\r\n        background-color: #e3f2fd;\r\n        color: #1565c0;\r\n        border: 1px solid #90caf9;\r\n      }\r\n      .connected-message {\r\n        background-color: #e8f5e9;\r\n        color: #2e7d32;\r\n        border: 1px solid #a5d6a7;\r\n      }\r\n    </style>\r\n    <script src=\"https://bobboteck.github.io/joy/joy.js\"></script>\r\n  </head>\r\n  <body>\r\n    <div class=\"topnav\">\r\n      <h1>Charge & Go</h1>\r\n    </div>\r\n    <div id=\"errorMessage\" class=\"message error-message\">\r\n      There are some issues with your connection to the device. Please reload\r\n      the page.\r\n    </div>\r\n    <div id=\"connectingMessage\" class=\"message connecting-message\">\r\n      Connecting to the device...\r\n    </div>\r\n    <div id=\"connectedMessage\" class=\"message connected-message\">\r\n      Connected to the device.\r\n    </div>\r\n    <div class=\"content\">\r\n      <div class=\"card\">\r\n        <h2>Output - GPIO 2</h2>\r\n        <p class=\"state\">Speed</p>\r\n        <div class=\"slidecontainer\">\r\n          <input type=\"range\" min=\"-127\" max=\"127\" value=\"0\" id=\"speedSlider\" />\r\n        </div>\r\n        <p class=\"state\">Direction</p>\r\n        <div class=\"slidecontainer\">\r\n          <input\r\n            type=\"range\"\r\n            min=\"-127\"\r\n            max=\"127\"\r\n            value=\"0\"\r\n            id=\"directionSlider\"\r\n          />\r\n        </div>\r\n        <p class=\"state\">Distance</p>\r\n        <div class=\"slidecontainer\">\r\n          <p><span id=\"wallDistance\">0</span> cm</p>\r\n        </div>\r\n        <p class=\"state\">ARM</p>\r\n        <div>\r\n          Extend arm\r\n          <label class=\"switch\">\r\n            <input type=\"checkbox\" id=\"armCheckbox\" />\r\n            <span class=\"slider\"></span>\r\n          </label>\r\n        </div>\r\n        <p class=\"state\">Control</p>\r\n        <div\r\n          id=\"joyDiv\"\r\n          style=\"width: 200px; height: 200px; margin-bottom: 20px\"\r\n        ></div>\r\n      </div>\r\n    </div>\r\n    <script>\r\n      // const gateway = `ws://${window.location.hostname}/ws`;\r\n      const gateway = `ws://192.168.0.183/ws`;\r\n      const REFRESH_RATE_IN_MS = 25;\r\n\r\n      let websocket;\r\n      let joy;\r\n      let joyIntervalId;\r\n      let prevX = 0;\r\n      let prevY = 0;\r\n\r\n      window.addEventListener(\"load\", onLoad);\r\n\r\n      function initWebSocket() {\r\n        console.log(\"Trying to open a WebSocket connection...\");\r\n        websocket = new WebSocket(gateway);\r\n        websocket.onopen = onOpen;\r\n        websocket.onclose = onClose;\r\n        websocket.onmessage = onMessage;\r\n        websocket.onerror = onError;\r\n        document.getElementById(\"connectingMessage\").style.display = \"block\";\r\n      }\r\n\r\n      function onOpen(event) {\r\n        console.log(\"Connection opened\");\r\n        document.getElementById(\"errorMessage\").style.display = \"none\";\r\n        document.getElementById(\"connectingMessage\").style.display = \"none\";\r\n        document.getElementById(\"connectedMessage\").style.display = \"block\";\r\n      }\r\n\r\n      function onClose(event) {\r\n        clearInterval(joyIntervalId);\r\n        console.log(\"Connection closed\");\r\n        websocket = null;\r\n        setTimeout(initWebSocket, 2000);\r\n      }\r\n\r\n      function onMessage(event) {\r\n        const data = JSON.parse(event.data);\r\n        document.getElementById(\"wallDistance\").innerText = data.wallDistance;\r\n        document.getElementById(\"speedSlider\").value = data.speed;\r\n        document.getElementById(\"directionSlider\").value = data.direction;\r\n        document.getElementById(\"armCheckbox\").checked = data.arm;\r\n      }\r\n\r\n      function onLoad(event) {\r\n        initWebSocket();\r\n        initButton();\r\n        joy = new JoyStick(\"joyDiv\");\r\n        joyIntervalId = setInterval(joystickUpdated, REFRESH_RATE_IN_MS);\r\n      }\r\n\r\n      function onError(event) {\r\n        console.error(\"WebSocket error:\", event);\r\n        document.getElementById(\"errorMessage\").style.display = \"block\";\r\n      }\r\n\r\n      function sendWebsocketMessage(message) {\r\n        if (websocket && websocket.readyState === WebSocket.OPEN) {\r\n          websocket.send(message);\r\n        }\r\n      }\r\n\r\n      function initButton() {\r\n        document\r\n          .getElementById(\"speedSlider\")\r\n          .addEventListener(\r\n            \"input\",\r\n            debounce(speedUpdated, REFRESH_RATE_IN_MS)\r\n          );\r\n        document\r\n          .getElementById(\"directionSlider\")\r\n          .addEventListener(\r\n            \"input\",\r\n            debounce(directionUpdated, REFRESH_RATE_IN_MS)\r\n          );\r\n        document\r\n          .getElementById(\"armCheckbox\")\r\n          .addEventListener(\"input\", armUpdated);\r\n      }\r\n\r\n      function speedUpdated() {\r\n        const sliderValue = parseInt(\r\n          document.getElementById(\"speedSlider\").value\r\n        );\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setSpeed\", speed: sliderValue })\r\n        );\r\n      }\r\n\r\n      function directionUpdated() {\r\n        const sliderValue = parseInt(\r\n          document.getElementById(\"directionSlider\").value\r\n        );\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setDirection\", direction: sliderValue })\r\n        );\r\n      }\r\n\r\n      function joystickUpdated() {\r\n        const xValue = Math.floor((joy.GetX() * 127) / 100);\r\n        const yValue = Math.floor((joy.GetY() * 127) / 100);\r\n\r\n        if (prevX == xValue && prevY == yValue) {\r\n          return;\r\n        }\r\n\r\n        prevX = xValue;\r\n        prevY = yValue;\r\n\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setDirection\", direction: xValue })\r\n        );\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setSpeed\", speed: yValue })\r\n        );\r\n      }\r\n\r\n      function armUpdated() {\r\n        const checkboxValue = document.getElementById(\"armCheckbox\").checked;\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setArm\", value: checkboxValue })\r\n        );\r\n      }\r\n\r\n      function debounce(callback, wait) {\r\n        let timeoutId = null;\r\n        return function (...args) {\r\n          window.clearTimeout(timeoutId);\r\n          timeoutId = window.setTimeout(() => {\r\n            callback(...args);\r\n          }, wait);\r\n        };\r\n      }\r\n    </script>\r\n  </body>\r\n</html>\r\n";

void setup() {
  Serial.begin(115200);

  // Hello, we are alive. Show led flashing
  rgbLedWrite(RGB_BUILTIN, 100, 0, 0);  //red
  delay(1000);
  rgbLedWrite(RGB_BUILTIN, 0, 100, 0);  //green
  delay(1000);

  // ULTRASONIC
  pinMode(PIN_ULTRASONIC_TRIGGER, OUTPUT);
  pinMode(PIN_ULTRASONIC_ECHO, INPUT);

  // MOTORS
  pinMode(PIN_ENCODER_LEFT, INPUT_PULLUP);
  pinMode(PIN_ENCODER_RIGHT, INPUT_PULLUP);


  ledcAttach(PIN_ENA_LEFT, 20000, 8);
  ledcAttach(PIN_ENA_RIGHT, 20000, 8);
  pinMode(PIN_DIR_1_RIGHT, OUTPUT);
  pinMode(PIN_DIR_2_RIGHT, OUTPUT);
  pinMode(PIN_DIR_1_LEFT, OUTPUT);
  pinMode(PIN_DIR_2_LEFT, OUTPUT);

  attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_LEFT), encoderInterruptLeft, RISING);
  attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_RIGHT), encoderInterruptRight, RISING);

  // PID
  pidLeft.begin(&pidState.leftInput, &pidState.leftOutput, &pidState.leftSetpoint, pidState.leftP, pidState.leftI, pidState.leftD);

  pidRight.begin(&pidState.rightInput, &pidState.rightOutput, &pidState.rightSetpoint, pidState.rightP, pidState.rightI, pidState.rightD);

  pidDir.begin(&pidState.dirInput, &pidState.dirOutput, &pidState.dirSetpoint, pidState.dirP, pidState.dirI, pidState.dirD);
  pidDir.setOutputLimits(-0.5, 0.5);

  // I2C
  Wire.begin(PIN_DSPL_SDA, PIN_DSPL_SCL);

  // DISPLAY
  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("SSD1306 allocation failed"));
    for (;;)
      ;  // Don't proceed, loop forever
  }

  //SERVO
  pinMode(PIN_SERVO, OUTPUT);
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  myservo.setPeriodHertz(50);             // standard 50 hz servo
  myservo.attach(PIN_SERVO, 1000, 2000);  // attaches the servo on pin 18 to the servo object

  //servo starts moving
  // myservo.write(98);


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
  updateDistanceFromUltrasonicTick.start();
  notifyClientsTick.start();
  setMotorsSpeedBasedOnStateTick.start();
  showSpeedTick.start();
  updatePidTick.start();
  // END
}
