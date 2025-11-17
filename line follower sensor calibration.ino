#include <TickTwo.h>
// CONCLUSION: adjusted_for_background oscillates between -200 and 200

// Configuration constants
const int SAMPLE_COUNT = 16;  // Increased for better noise handling
const int CALIBRATION_SAMPLE_COUNT = 1024;
const int SAMPLE_INTERVAL_MS = 4;  // Keep fast sampling rate
const int NUM_SENSORS = 4;
const int SENSOR_PINS[NUM_SENSORS] = { 10, 9, 8, 7 };
const int SENSOR_WEIGHTS[NUM_SENSORS] = { -15, -5, 5, 15 };

int sensorData[4][SAMPLE_COUNT] = { 0 };
int it = 0;

int background_sensor_average = 0;
int adjusted_for_background = 0;
void readLineSensor() {
  for (int sens = 0; sens < NUM_SENSORS; sens++) {
    sensorData[sens][it] = analogReadMilliVolts(SENSOR_PINS[sens]);
  }
  it = (it + 1) % SAMPLE_COUNT;

  if (it == 0) {
    int average = 0;
    for (int sens = 0; sens < NUM_SENSORS; sens++) {
      long sensor_average = 0;
      for (int it = 0; it < SAMPLE_COUNT; it++) {
        sensor_average += sensorData[sens][it];
      }
      sensor_average = sensor_average / SAMPLE_COUNT;
      Serial.printf("%d:%d,", sens + 1, sensor_average);
      average = average + sensor_average * SENSOR_WEIGHTS[sens];
    }
    adjusted_for_background = average - background_sensor_average;
    Serial.printf("weighted:%d,background:%d,adjusted:%d,\n", average, background_sensor_average, adjusted_for_background);
  }
}

// iterate over all sensors for CALIBRATION_SAMPLE_COUNT and compute background average
void compute_background_average() {
  long long average = 0;
  for (int sample = 0; sample < CALIBRATION_SAMPLE_COUNT; sample++) {
    for (int sens = 0; sens < NUM_SENSORS; sens++) {
      average = average + analogReadMilliVolts(SENSOR_PINS[sens]) * SENSOR_WEIGHTS[sens];
    }
    delay(SAMPLE_INTERVAL_MS);
  }
  background_sensor_average = average / CALIBRATION_SAMPLE_COUNT;
}

TickTwo readLineSensorTick(readLineSensor, SAMPLE_INTERVAL_MS);

void loop() {
  readLineSensorTick.update();
}

void setup() {
  Serial.begin(115200);
  Serial.println("Sleeping");
  delay(2000);
  Serial.println("Calibrating");
  compute_background_average();
  Serial.print("Average is");
  Serial.println(background_sensor_average);
  // Initialize your TickTwo timer
  // analogSetAttenuation(ADC_ATTEN_DB_0);

  readLineSensorTick.start();
}
