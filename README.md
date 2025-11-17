# esp32-charge-go
# Project hardware
- [ESP32 S3 zero](https://www.waveshare.com/wiki/ESP32-S3-Zero#Arduino) - [purchased from aliexpress](https://www.aliexpress.com/item/1005006862681936.html)

# Setup using Arduino IDE
1. Download arduino
2. On the right hand side, go to board manager and search for [esp32](https://github.com/espressif/arduino-esp32) and click install
3. On the right hand side, go to library manager and search and install the following libraries: 
   - [ESPAsyncWebServer](https://github.com/ESP32Async/ESPAsyncWebServer) - host the webpage on arduino & supports websocket protocol
   - [AsyncTCP](https://github.com/ESP32Async/AsyncTCP) - needed for ESPAsyncWebServer
   - [arduinojson](https://arduinojson.org) - needed do decode and encode JSON payload received from web app
   - [ESP32Servo](https://madhephaestus.github.io/ESP32Servo/annotated.html)
   - [QTRSensors](https://github.com/pololu/qtr-sensors-arduino) - used to read the line sensors
   - [TickerTwo](https://github.com/sstaub/TickTwo) - 
   - [ArduPID](https://github.com/PowerBroker2/ArduPID)
4. Plug in the esp32, select the correct board (see screenshot bellow) and make sure `USB CDC on boot` is enabled before flashing the .ino file to enable serial monitor.

| Install esp32 board | Install additional websocket library| Select the correct board|
| --- | ---|---|
|![image](https://github.com/user-attachments/assets/2a7c9237-7754-4c0d-a33b-df67a0c1e4ae)|![image](https://github.com/user-attachments/assets/94c2496c-a0a0-49ec-8b6c-33c1066d1b87)|![image](https://github.com/user-attachments/assets/1d590368-3d48-4aef-be8e-6314082e711c)|

