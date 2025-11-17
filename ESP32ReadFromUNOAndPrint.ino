#define RXD1 1
#define TXD1 2

void setup() {
  //Initialize serial and wait for port to open:
  Serial.begin(115200);

  // prints title with ending line break
  Serial.println("Hello from serial");
  Serial1.begin(115200, SERIAL_8N1, RXD1, TXD1);
}


void loop() {
  // Serial.println("hi");
  // read from port 1, send to port 0:
  if (Serial1.available()) {
    String data = Serial1.readStringUntil('\n');
    Serial.print("Received");
    Serial.println(data.toInt());
  }

  // read from port 0, send to port 1:
  if (Serial.available()) {
    int inByte = Serial.read();
    //Serial.write(inByte);
    Serial1.write(inByte);
  }
  // delay(100);
}
