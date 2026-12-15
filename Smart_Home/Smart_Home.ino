#include <Arduino.h>

void setup() {
  Serial.begin(115200);
  // Start E6 on its own task so HTTP and IR activity cannot stall its timer.
  setupDoorAlert();
  if (xTaskCreate(doorAlarmTask, "Door alert", 3072, nullptr, 2, nullptr) != pdPASS) {
    Serial.println("Could not start door alert task");
  }
  setupRemote();
  setupPresence();
}

// Poll M11 presence and service the M12 dashboard and IR receiver.
void loop() {
  updatePresence();
  updateRemote();
  delay(1);
}
