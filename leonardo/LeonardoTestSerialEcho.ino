/**
A simple sketch that will make arduino reply with the data it just received.
If you send hello, it should also say hello.
Pins 0 and 1 are used for Serial1, while the usb is used for Serial
*/
String inputString = "";  // a String to hold incoming data

void setup() {
  // initialize serial communication with computer
  Serial.begin(115200);
  // initialize serial communication with esp32
  Serial1.begin(115200);
  // reserve 200 bytes for the inputString:
  inputString.reserve(200);

  delay(100);
  Serial.println("Setup completed! You should see the data received on pins Serial1 from now on!");
}
void onStringReceivedOnSerial() {
  // Show the data received to pc
  Serial.print("Data received from ESP: ");
  Serial.println(inputString);
  // echo (send the same data) to esp32
  Serial1.println(inputString);
}
void readSerial() {
  while (Serial1.available()) {
    // get the new byte:
    char inChar = (char)Serial1.read();
    // add it to the inputString
    inputString += inChar;

    // if the incoming character is a newline do something about it:
    if (inChar == '\n') {
      inputString.trim(); // trim carriage returns ('\r') from println
      onStringReceivedOnSerial();
      // reset the string
      inputString = "";
    }
  }
}

void loop() {
  readSerial();
}
