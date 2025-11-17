// Import required libraries
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

#define RGB_BUILTIN 21

#define RXD1 6
#define TXD1 5

const char *ssid = "Flappy mercusys";
const char *password = "cocacola";

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

void handleWebSocketMessage(void *arg, uint8_t *data, size_t len) {
  AwsFrameInfo *info = (AwsFrameInfo *)arg;
  if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
    data[len] = 0;
    // Send the data to computer
    Serial.printf("WebSocket received data: '%s'\n", (char *)data);
    // Send the data to Arduino
    Serial1.println((char *)data);
  }
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
             void *arg, uint8_t *data, size_t len) {
  switch (type) {
    case WS_EVT_CONNECT:
      Serial.printf("WebSocket client #%u connected\n", client->id());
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

// The webpage we are serving
const char index_html[] PROGMEM = "<!DOCTYPE html>\r\n<html>\r\n  <head>\r\n    <title>Charge & Go</title>\r\n    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\" />\r\n    <link rel=\"icon\" href=\"data:,\" />\r\n    <style>\r\n      html {\r\n        font-family: Arial, Helvetica, sans-serif;\r\n        text-align: center;\r\n      }\r\n      h1 {\r\n        font-size: 1.8rem;\r\n        color: white;\r\n      }\r\n      h2 {\r\n        font-size: 1.5rem;\r\n        font-weight: bold;\r\n        color: #143642;\r\n      }\r\n      .topnav {\r\n        overflow: hidden;\r\n        background-color: #143642;\r\n      }\r\n      body {\r\n        margin: 0;\r\n      }\r\n      .content {\r\n        padding: 30px;\r\n        max-width: 600px;\r\n        margin: 0 auto;\r\n      }\r\n      .card {\r\n        background-color: #f8f7f9;\r\n        box-shadow: 2px 2px 12px 1px rgba(140, 140, 140, 0.5);\r\n        padding-top: 10px;\r\n        padding-bottom: 20px;\r\n      }\r\n      .button {\r\n        padding: 15px 50px;\r\n        font-size: 24px;\r\n        text-align: center;\r\n        outline: none;\r\n        color: #fff;\r\n        background-color: #0f8b8d;\r\n        border: none;\r\n        border-radius: 5px;\r\n        -webkit-touch-callout: none;\r\n        -webkit-user-select: none;\r\n        -khtml-user-select: none;\r\n        -moz-user-select: none;\r\n        -ms-user-select: none;\r\n        user-select: none;\r\n        -webkit-tap-highlight-color: rgba(0, 0, 0, 0);\r\n      }\r\n      .button:active {\r\n        background-color: #0f8b8d;\r\n        box-shadow: 2 2px #cdcdcd;\r\n        transform: translateY(2px);\r\n      }\r\n      .state {\r\n        font-size: 1.5rem;\r\n        color: #8c8c8c;\r\n        font-weight: bold;\r\n      }\r\n      .switch {\r\n        position: relative;\r\n        display: inline-block;\r\n        width: 50px;\r\n        height: 24px;\r\n      }\r\n      .switch input {\r\n        display: none;\r\n      }\r\n      .slider {\r\n        position: absolute;\r\n        cursor: pointer;\r\n        inset: 0;\r\n        background: #ccc;\r\n        border-radius: 24px;\r\n        transition: 0.3s;\r\n      }\r\n      .slider::before {\r\n        content: \"\";\r\n        position: absolute;\r\n        width: 18px;\r\n        height: 18px;\r\n        left: 3px;\r\n        bottom: 3px;\r\n        background: #fff;\r\n        border-radius: 50%;\r\n        transition: 0.3s;\r\n      }\r\n      input:checked + .slider {\r\n        background: #2196f3;\r\n      }\r\n      input:checked + .slider::before {\r\n        transform: translateX(26px);\r\n      }\r\n      .message {\r\n        padding: 10px;\r\n        margin: 10px auto;\r\n        border-radius: 4px;\r\n        display: none; /* Hidden by default */\r\n        max-width: 600px;\r\n      }\r\n      .error-message {\r\n        background-color: #ffebee;\r\n        color: #c62828;\r\n        border: 1px solid #ef9a9a;\r\n      }\r\n      .connecting-message {\r\n        background-color: #e3f2fd;\r\n        color: #1565c0;\r\n        border: 1px solid #90caf9;\r\n      }\r\n      .connected-message {\r\n        background-color: #e8f5e9;\r\n        color: #2e7d32;\r\n        border: 1px solid #a5d6a7;\r\n      }\r\n    </style>\r\n    <script src=\"https://bobboteck.github.io/joy/joy.js\"></script>\r\n  </head>\r\n  <body>\r\n    <div class=\"topnav\">\r\n      <h1>Charge & Go</h1>\r\n    </div>\r\n    <div id=\"errorMessage\" class=\"message error-message\">\r\n      There are some issues with your connection to the device. Please reload\r\n      the page.\r\n    </div>\r\n    <div id=\"connectingMessage\" class=\"message connecting-message\">\r\n      Connecting to the device...\r\n    </div>\r\n    <div id=\"connectedMessage\" class=\"message connected-message\">\r\n      Connected to the device.\r\n    </div>\r\n    <div class=\"content\">\r\n      <div class=\"card\">\r\n        <h2>Output - GPIO 2</h2>\r\n        <p class=\"state\">Speed</p>\r\n        <div class=\"slidecontainer\">\r\n          <input type=\"range\" min=\"-250\" max=\"250\" value=\"0\" id=\"speedSlider\" />\r\n        </div>\r\n        <p class=\"state\">Direction</p>\r\n        <div class=\"slidecontainer\">\r\n          <input\r\n            type=\"range\"\r\n            min=\"-100\"\r\n            max=\"100\"\r\n            value=\"0\"\r\n            id=\"directionSlider\"\r\n          />\r\n        </div>\r\n        <p class=\"state\">Auto Drive</p>\r\n        <div>\r\n          Enable auto Drive\r\n          <label class=\"switch\">\r\n            <input type=\"checkbox\" id=\"autoDriveCheckbox\" />\r\n            <span class=\"slider\"></span>\r\n          </label>\r\n        </div>\r\n        <p class=\"state\">ARM</p>\r\n        <div>\r\n          Extend arm\r\n          <label class=\"switch\">\r\n            <input type=\"checkbox\" id=\"armCheckbox\" />\r\n            <span class=\"slider\"></span>\r\n          </label>\r\n        </div>\r\n        <p class=\"state\">Control</p>\r\n        <div\r\n          id=\"joyDiv\"\r\n          style=\"width: 200px; height: 200px; margin-bottom: 20px\"\r\n        ></div>\r\n      </div>\r\n    </div>\r\n    <script>\r\n       const gateway = `ws://${window.location.hostname}/ws`;\r\n      //const gateway = `ws://192.168.0.183/ws`;\r\n      const REFRESH_RATE_IN_MS = 25;\r\n\r\n      let websocket;\r\n      let joy;\r\n      let joyIntervalId;\r\n      let prevX = 0;\r\n      let prevY = 0;\r\n\r\n      window.addEventListener(\"load\", onLoad);\r\n\r\n      function initWebSocket() {\r\n        console.log(\"Trying to open a WebSocket connection...\");\r\n        websocket = new WebSocket(gateway);\r\n        websocket.onopen = onOpen;\r\n        websocket.onclose = onClose;\r\n        websocket.onmessage = onMessage;\r\n        websocket.onerror = onError;\r\n        document.getElementById(\"connectingMessage\").style.display = \"block\";\r\n      }\r\n\r\n      function onOpen(event) {\r\n        console.log(\"Connection opened\");\r\n        document.getElementById(\"errorMessage\").style.display = \"none\";\r\n        document.getElementById(\"connectingMessage\").style.display = \"none\";\r\n        document.getElementById(\"connectedMessage\").style.display = \"block\";\r\n      }\r\n\r\n      function onClose(event) {\r\n        clearInterval(joyIntervalId);\r\n        console.log(\"Connection closed\");\r\n        websocket = null;\r\n        setTimeout(initWebSocket, 2000);\r\n      }\r\n\r\n      function onMessage(event) {\r\n        const data = JSON.parse(event.data);\r\n        document.getElementById(\"speedSlider\").value = data.speed;\r\n        document.getElementById(\"directionSlider\").value = data.direction;\r\n        document.getElementById(\"armCheckbox\").checked = data.arm;\r\n        document.getElementById(\"autoDriveCheckbox\").checked = data.autoDrive;\r\n      }\r\n\r\n      function onLoad(event) {\r\n        initWebSocket();\r\n        initButton();\r\n        joy = new JoyStick(\"joyDiv\");\r\n        joyIntervalId = setInterval(joystickUpdated, REFRESH_RATE_IN_MS);\r\n      }\r\n\r\n      function onError(event) {\r\n        console.error(\"WebSocket error:\", event);\r\n        document.getElementById(\"errorMessage\").style.display = \"block\";\r\n      }\r\n\r\n      function sendWebsocketMessage(message) {\r\n        if (websocket && websocket.readyState === WebSocket.OPEN) {\r\n          websocket.send(message);\r\n        }\r\n      }\r\n\r\n      function initButton() {\r\n        document\r\n          .getElementById(\"speedSlider\")\r\n          .addEventListener(\r\n            \"input\",\r\n            debounce(speedUpdated, REFRESH_RATE_IN_MS)\r\n          );\r\n        document\r\n          .getElementById(\"directionSlider\")\r\n          .addEventListener(\r\n            \"input\",\r\n            debounce(directionUpdated, REFRESH_RATE_IN_MS)\r\n          );\r\n        document\r\n          .getElementById(\"armCheckbox\")\r\n          .addEventListener(\"input\", armUpdated);\r\n        document\r\n          .getElementById(\"autoDriveCheckbox\")\r\n          .addEventListener(\"input\", armUpdated);\r\n      }\r\n\r\n      function speedUpdated() {\r\n        const sliderValue = parseInt(\r\n          document.getElementById(\"speedSlider\").value\r\n        );\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setSpeed\", speed: sliderValue })\r\n        );\r\n      }\r\n\r\n      function directionUpdated() {\r\n        const sliderValue = parseInt(\r\n          document.getElementById(\"directionSlider\").value\r\n        );\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setDirection\", direction: sliderValue })\r\n        );\r\n      }\r\n\r\n      function joystickUpdated() {\r\n        const xValue = joy.GetX();\r\n        const yValue = joy.GetY() * 2;\r\n\r\n        if (prevX == xValue && prevY == yValue) {\r\n          return;\r\n        }\r\n\r\n        prevX = xValue;\r\n        prevY = yValue;\r\n\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setDirection\", direction: xValue })\r\n        );\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setSpeed\", speed: yValue })\r\n        );\r\n      }\r\n\r\n      function armUpdated() {\r\n        const checkboxValue = document.getElementById(\"armCheckbox\").checked;\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setArm\", value: checkboxValue })\r\n        );\r\n      }\r\n\r\n      function armUpdated() {\r\n        const checkboxValue =\r\n          document.getElementById(\"autoDriveCheckbox\").checked;\r\n        sendWebsocketMessage(\r\n          JSON.stringify({ action: \"setAutoDrive\", value: checkboxValue })\r\n        );\r\n      }\r\n\r\n      function debounce(callback, wait) {\r\n        let timeoutId = null;\r\n        return function (...args) {\r\n          window.clearTimeout(timeoutId);\r\n          timeoutId = window.setTimeout(() => {\r\n            callback(...args);\r\n          }, wait);\r\n        };\r\n      }\r\n    </script>\r\n  </body>\r\n</html>\r\n";


void setup() {
  // Don't forget to have usb CDC enabled on boot set to 'Enabled'
  Serial.begin(115200);                           // Serial is used for communication between ESP and computer (Arduino serial monitor)
  Serial1.begin(115200, SERIAL_8N1, RXD1, TXD1);  // Serial1 is used for communication between ESP and Arduino

  neopixelWrite(RGB_BUILTIN, 200, 0, 0);  // turn led red to know that we are still setting up
  // WIFI
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }
  Serial.println(WiFi.localIP());

  neopixelWrite(RGB_BUILTIN, 200, 0, 0);  // turn led green to know that we are connected and ready to go
  delay(1000);

  initWebSocket();
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/html", index_html);
  });
  server.begin();
}

void loop() {
  ws.cleanupClients();

  // Read data from arduino, send it to all clients and print it in console
  if (Serial1.available()) {
    String data = Serial1.readStringUntil('\n');
    data.trim();

    ws.textAll(data);
    Serial.printf("Received data from Arduino (%d): ", data.length());
    Serial.println(data);
  }
  // Read data from computer, send it to Adruino and all clients
  if (Serial.available()) {
    String data = Serial.readStringUntil('\n');
    data.trim();
    
    Serial1.println(data);
    ws.textAll(data);

    Serial.print("Received data from computer: ");
    Serial.println(data);
  }

  // Turn on the led
  if ((millis() / 1024) % 4 == 0) {
    neopixelWrite(RGB_BUILTIN, 0, 0, 0);  // turn off led
  }
  if ((millis() / 1024) % 4 == 1) {
    neopixelWrite(RGB_BUILTIN, 5, 0, 0);  // red
  }
  if ((millis() / 1024) % 4 == 2) {
    neopixelWrite(RGB_BUILTIN, 5, 5, 0);  // yellow
  }
  if ((millis() / 1024) % 4 == 3) {
    neopixelWrite(RGB_BUILTIN, 0, 0, 5);  // blue
  }
}
