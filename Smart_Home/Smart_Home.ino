#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  setupDoorAlert();
  if (xTaskCreate(doorAlarmTask, "Door alert", 3072, nullptr, 2, nullptr) != pdPASS) {
    Serial.println("Could not start door alert task");
  }
  setupRemote();
  setupPresence();
}

void loop() {
  updatePresence();
  updateRemote();
  delay(1);
}
