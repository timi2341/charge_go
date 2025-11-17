#include "Ticker.h"

#define SAMPLE_COUNT 4
#define CALIBRATION_SAMPLE_COUNT 32
#define NUM_SENSORS 4
const int SENSOR_PINS[NUM_SENSORS] = { A0, A1, A2, A3 };
const int SENSOR_WEIGHTS[NUM_SENSORS] = { -15, -5, 5, 15 };

int lineSensorReadings[NUM_SENSORS][SAMPLE_COUNT] = { 0 };
int lineSensorReadingIteration = 0;

int lineSensorReadingAverage = 0;

void calibrateLineFollower() {
  // Serial.println("START Calibrating line sensor!");

  // start reading values
  long long average = 0;
  for (int sample = 0; sample < CALIBRATION_SAMPLE_COUNT; sample++) {

    for (int sens = 0; sens < NUM_SENSORS; sens++) {
      average = average + analogRead(SENSOR_PINS[sens]) * SENSOR_WEIGHTS[sens];
    }
  }
  lineSensorReadingAverage = average / CALIBRATION_SAMPLE_COUNT;

  // Serial.print("END Calibrating line sensor!");
}

void readLineSensor() {
  for (int sens = 0; sens < NUM_SENSORS; sens++) {
    lineSensorReadings[sens][lineSensorReadingIteration] = analogRead(SENSOR_PINS[sens]);
  }
  lineSensorReadingIteration = (lineSensorReadingIteration + 1) % SAMPLE_COUNT;

  // we filled up the vection with new readings
  // compute the witghted average and store it
  if (lineSensorReadingIteration == 0) {
    int average = 0;
    for (int sens = 0; sens < NUM_SENSORS; sens++) {
      long sensor_average = 0;
      for (int it = 0; it < SAMPLE_COUNT; it++) {
        sensor_average += lineSensorReadings[sens][it];
      }
      sensor_average = sensor_average / SAMPLE_COUNT;
      // Serial.printf("%d:%d,", sens + 1, sensor_average);
      average = average + sensor_average * SENSOR_WEIGHTS[sens];
    }
    Serial.println(average-lineSensorReadingAverage);
    // Serial.printf("weighted:%d,background:%d,adjusted:%d,\n", average, state.lineCalibrationAverage, state.lineDeviation);
  }
}

int state=0;
void blink(){
  digitalWrite(LED_BUILTIN, state? HIGH:LOW);
  state=state?0:1;
}

Ticker readLineSensorTick(readLineSensor, 50);
Ticker blinkTick(blink, 500); 

void setup() {
  Serial.begin(115200);
  calibrateLineFollower();

  pinMode(LED_BUILTIN, OUTPUT);

  readLineSensorTick.start();
  blinkTick.start();
}

void loop() {
  // read the value from the sensor:
  readLineSensorTick.update();
  blinkTick.update();
}
