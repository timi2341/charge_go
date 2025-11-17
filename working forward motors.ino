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

// LED part
#ifdef ESP32
#define RGB_BUILTIN 21
#else
#define RGB_BUILTIN LED_BUILTIN
#endif
#define RGB_BRIGHTNESS 100

// Replace with your network credentials
const char *ssid = "Flappy2.4";
const char *password = "cocacola";

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// variables and pin definitions
int speedValue = 0;
int onlineDirectionValue = 127;  // Default center position
bool armState = false;
int wallDistance = 0;
bool autoDrive = false;

Servo myservo;
const int servoPin = 13;
//motors pins
int ena = 7;
int enb = 12;
int mtap1 = 8;
int mtap2 = 9;
int mtbp1 = 10;
int mtbp2 = 11;
int proxy = 6;
int btn = 5;
bool lastBtnState = 0;  // the previous state from the input pin
bool led_state = 0;     // the current state of LED
int button_state;       // the current state of button
int last_button_state;


void notifyClients() {
  //TODO fix duplicates
  StaticJsonDocument<200> doc;
  doc["speed"] = speedValue;
  doc["direction"] = onlineDirectionValue;
  doc["arm"] = armState;
  doc["wallDistance"] = wallDistance;
  doc["autoDrive"] = autoDrive;

  String jsonString;
  serializeJson(doc, jsonString);
  ws.textAll(jsonString);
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
        speedValue = doc["speed"];
        Serial.printf("Updated speed: %d\n", speedValue);
      } else if (action == "setDirection" && doc.containsKey("direction")) {
        onlineDirectionValue = doc["direction"];
        Serial.printf("Updated direction: %d\n", onlineDirectionValue);
      } else if (action == "setArm" && doc.containsKey("value")) {
        armState = doc["value"];
        Serial.printf("Arm state changed: %s\n", armState ? "ON" : "OFF");
      }

      // Notify all clients of the updated values
      notifyClients();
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
      //TODO fix duplicates

      doc["speed"] = speedValue;
      doc["direction"] = onlineDirectionValue;
      doc["arm"] = armState;


      serializeJson(doc, jsonString);
      client->text(jsonString);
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
void setRightMotorDirectionForward(bool b) {
  if (b) {
    digitalWrite(mtbp1, LOW);
    digitalWrite(mtbp2, HIGH);
  } else {
    digitalWrite(mtbp2, LOW);
    digitalWrite(mtbp1, HIGH);
  }
}
void setLeftMotorDirectionForward(bool b) {
  if (b) {
    digitalWrite(mtap1, LOW);
    digitalWrite(mtap2, HIGH);
  } else {
    digitalWrite(mtap2, LOW);
    digitalWrite(mtap1, HIGH);
  }
}
void setMotorSpeeds(int direction, int speed) {
  if (speed < 0) {
    setRightMotorDirectionForward(false);
    setLeftMotorDirectionForward(false);
    speed = -speed;
    direction = 255 - direction;
  } else {
    setRightMotorDirectionForward(true);
    setLeftMotorDirectionForward(true);
  }
  int offset = direction;
  if (direction > 127) {
    //car has to turn right
    offset -= 127;
    if (speed + offset < 256) {
      analogWrite(enb, speed);
      analogWrite(ena, speed + offset);
    } else {  //if left wheel cant turn any faster turn right wheel slower
      analogWrite(enb, 255);
      analogWrite(ena, 255 - (speed + offset - 255));
    }
  } else {
    //car has to turn left
    offset = 127 - offset;
    if (speed + offset < 256) {
      analogWrite(ena, speed);
      analogWrite(enb, speed + offset);
    } else {  //if left wheel cant turn any faster turn right wheel slower
      analogWrite(ena, 255);
      analogWrite(enb, 255 - (speed + offset - 255));
    }
  }
}
//##################################################
void loop() {
  ws.cleanupClients();
#ifdef ESP32
  // if (!armState) {
  //   neopixelWrite(RGB_BUILTIN, 0, 0, 0);  //red
  // } else {
  //   neopixelWrite(RGB_BUILTIN, 0, 100, 0);  //red
  // }
#else
  digitalWrite(RGB_BUILTIN, armState ? LOW : HIGH);
#endif
  setMotorSpeeds(onlineDirectionValue, speedValue);
}
//###########################################
////////////////////////////////////
const char index_html[] PROGMEM = "<!DOCTYPE html>\r\n<html>\r\n  <head>\r\n    <title>ESP Web Server</title>\r\n    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\" />\r\n    <link rel=\"icon\" href=\"data:,\" />\r\n    <style>\r\n      html {\r\n        font-family: Arial, Helvetica, sans-serif;\r\n        text-align: center;\r\n      }\r\n      h1 {\r\n        font-size: 1.8rem;\r\n        color: white;\r\n      }\r\n      h2 {\r\n        font-size: 1.5rem;\r\n        font-weight: bold;\r\n        color: #143642;\r\n      }\r\n      .topnav {\r\n        overflow: hidden;\r\n        background-color: #143642;\r\n      }\r\n      body {\r\n        margin: 0;\r\n      }\r\n      .content {\r\n        padding: 30px;\r\n        max-width: 600px;\r\n        margin: 0 auto;\r\n      }\r\n      .card {\r\n        background-color: #f8f7f9;\r\n        box-shadow: 2px 2px 12px 1px rgba(140, 140, 140, 0.5);\r\n        padding-top: 10px;\r\n        padding-bottom: 20px;\r\n      }\r\n      .button {\r\n        padding: 15px 50px;\r\n        font-size: 24px;\r\n        text-align: center;\r\n        outline: none;\r\n        color: #fff;\r\n        background-color: #0f8b8d;\r\n        border: none;\r\n        border-radius: 5px;\r\n        -webkit-touch-callout: none;\r\n        -webkit-user-select: none;\r\n        -khtml-user-select: none;\r\n        -moz-user-select: none;\r\n        -ms-user-select: none;\r\n        user-select: none;\r\n        -webkit-tap-highlight-color: rgba(0, 0, 0, 0);\r\n      }\r\n      /*.button:hover {background-color: #0f8b8d}*/\r\n      .button:active {\r\n        background-color: #0f8b8d;\r\n        box-shadow: 2 2px #cdcdcd;\r\n        transform: translateY(2px);\r\n      }\r\n      .state {\r\n        font-size: 1.5rem;\r\n        color: #8c8c8c;\r\n        font-weight: bold;\r\n      }\r\n      .switch {\r\n        position: relative;\r\n        display: inline-block;\r\n        width: 50px;\r\n        height: 24px;\r\n      }\r\n\r\n      .switch input {\r\n        display: none;\r\n      }\r\n\r\n      .slider {\r\n        position: absolute;\r\n        cursor: pointer;\r\n        inset: 0;\r\n        background: #ccc;\r\n        border-radius: 24px;\r\n        transition: 0.3s;\r\n      }\r\n\r\n      .slider::before {\r\n        content: \"\";\r\n        position: absolute;\r\n        width: 18px;\r\n        height: 18px;\r\n        left: 3px;\r\n        bottom: 3px;\r\n        background: #fff;\r\n        border-radius: 50%;\r\n        transition: 0.3s;\r\n      }\r\n\r\n      input:checked + .slider {\r\n        background: #2196f3;\r\n      }\r\n\r\n      input:checked + .slider::before {\r\n        transform: translateX(26px);\r\n      }\r\n    </style>\r\n    <title>ESP Web Server</title>\r\n    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\" />\r\n    <link rel=\"icon\" href=\"data:,\" />\r\n    <script src=\"https://bobboteck.github.io/joy/joy.js\"></script>\r\n  </head>\r\n  <body>\r\n    <div class=\"topnav\">\r\n      <h1>ESP WebSocket Server</h1>\r\n    </div>\r\n    <div class=\"content\">\r\n      <div class=\"card\">\r\n        <h2>Output - GPIO 2</h2>\r\n        <p class=\"state\">Speed</p>\r\n        <div class=\"slidecontainer\">\r\n          <input type=\"range\" min=\"-255\" max=\"255\" value=\"0\" id=\"speedSlider\" />\r\n        </div>\r\n        <p class=\"state\">Direction</p>\r\n        <div class=\"slidecontainer\">\r\n          <input\r\n            type=\"range\"\r\n            min=\"0\"\r\n            max=\"255\"\r\n            value=\"127\"\r\n            id=\"directionSlider\"\r\n          />\r\n        </div>\r\n        <p class=\"state\">ARM</p>\r\n        <div>\r\n          Extend arm\r\n          <label class=\"switch\">\r\n            <input type=\"checkbox\" id=\"armCheckbox\" />\r\n            <span class=\"slider\"></span>\r\n          </label>\r\n        </div>\r\n        <p class=\"state\">Control</p>\r\n        <div\r\n          id=\"joyDiv\"\r\n          style=\"width: 200px; height: 200px; margin-bottom: 20px\"\r\n        ></div>\r\n      </div>\r\n    </div>\r\n    <script>\r\n      // var gateway = `ws://${window.location.hostname}/ws`;\r\n      var gateway = `ws://192.168.0.183/ws`;\r\n      var websocket;\r\n      var joy;\r\n      var joyIntervalId;\r\n      var prevX=0;\r\n      var prevY=0;\r\n      const REFRESH_RATE_IN_MS = 150;\r\n      window.addEventListener(\"load\", onLoad);\r\n\r\n      function initWebSocket() {\r\n        console.log(\"Trying to open a WebSocket connection...\");\r\n        websocket = new WebSocket(gateway);\r\n        websocket.onopen = onOpen;\r\n        websocket.onclose = onClose;\r\n        websocket.onmessage = onMessage; // <-- add this line\r\n      }\r\n      function onOpen(event) {\r\n        console.log(\"Connection opened\");\r\n      }\r\n      function onClose(event) {\r\n        clearInterval(joyIntervalId);\r\n        console.log(\"Connection closed\");\r\n        setTimeout(initWebSocket, 2000);\r\n      }\r\n      function onMessage(event) {\r\n        var state;\r\n        if (event.data == \"1\") {\r\n          state = \"ON\";\r\n        } else {\r\n          state = \"OFF\";\r\n        }\r\n      }\r\n      function onLoad(event) {\r\n        initWebSocket();\r\n        initButton();\r\n        joy = new JoyStick(\"joyDiv\");\r\n        joyIntervalId = setInterval(joystickUpdated, REFRESH_RATE_IN_MS);\r\n      }\r\n      function initButton() {\r\n        document\r\n          .getElementById(\"speedSlider\")\r\n          .addEventListener(\r\n            \"input\",\r\n            debounce(speedUpdated, REFRESH_RATE_IN_MS)\r\n          );\r\n        document\r\n          .getElementById(\"directionSlider\")\r\n          .addEventListener(\r\n            \"input\",\r\n            debounce(directionUpdated, REFRESH_RATE_IN_MS)\r\n          );\r\n        document\r\n          .getElementById(\"armCheckbox\")\r\n          .addEventListener(\"input\", armUpdated);\r\n      }\r\n      function speedUpdated() {\r\n        const sliderValue = parseInt(\r\n          document.getElementById(\"speedSlider\").value\r\n        );\r\n        websocket.send(\r\n          JSON.stringify({ action: \"setSpeed\", speed: sliderValue })\r\n        );\r\n      }\r\n      function directionUpdated() {\r\n        const sliderValue = parseInt(\r\n          document.getElementById(\"directionSlider\").value\r\n        );\r\n        websocket.send(\r\n          JSON.stringify({ action: \"setDirection\", direction: sliderValue })\r\n        );\r\n      }\r\n      function joystickUpdated() {\r\n        const xValue = Math.floor((joy.GetX() * 127) / 100)+127;\r\n        const yValue = Math.floor((joy.GetY() * 255) / 100);\r\n        if (prevX==xValue && prevY==yValue){\r\n          return;\r\n        }\r\n        prevX=xValue;\r\n        prevY=yValue;\r\n        websocket.send(\r\n          JSON.stringify({ action: \"setDirection\", direction: xValue })\r\n        );\r\n        websocket.send(JSON.stringify({ action: \"setSpeed\", speed: yValue }));\r\n      }\r\n      function armUpdated() {\r\n        const checkboxValue = document.getElementById(\"armCheckbox\").checked;\r\n        websocket.send(\r\n          JSON.stringify({ action: \"setArm\", value: checkboxValue })\r\n        );\r\n      }\r\n      function debounce(callback, wait) {\r\n        let timeoutId = null;\r\n        return function (...args) {\r\n          window.clearTimeout(timeoutId);\r\n          timeoutId = window.setTimeout(() => {\r\n            callback(...args);\r\n          }, wait);\r\n        };\r\n      }\r\n    </script>\r\n  </body>\r\n</html>\r\n";
void setup() {
  pinMode(ena, OUTPUT);
  pinMode(enb, OUTPUT);
  pinMode(mtap1, OUTPUT);
  pinMode(mtap2, OUTPUT);
  pinMode(mtbp1, OUTPUT);
  pinMode(mtbp2, OUTPUT);

  digitalWrite(mtap1, LOW);
  digitalWrite(mtap2, HIGH);
  digitalWrite(mtbp1, LOW);
  digitalWrite(mtbp2, HIGH);

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  myservo.setPeriodHertz(50);           // standard 50 hz servo
  myservo.attach(servoPin, 500, 2400);  // attaches the servo on pin 18 to the servo object
                                        // using default min/max of 1000us and 2000us
                                        // different servos may require different min/max settings
                                        // for an accurate 0 to 180 sweep
  pinMode(btn, INPUT_PULLUP);           // set ESP32 pin to input pull-up mode


  button_state = digitalRead(btn);

  Serial.begin(115200);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }
  Serial.println(WiFi.localIP());
  initWebSocket();
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/html", index_html);
  });
  server.begin();
}
