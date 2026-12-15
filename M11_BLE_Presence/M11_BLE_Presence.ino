
#include <BLE.h>

BLEUUID residentUUID("12345678-1234-1234-1234-123456789ABC");

const int ledPin = 18;
const unsigned long awayTime = 15000; // 15 seconds

unsigned long lastSeen = 0;
bool home = false;
bool residentSeenBefore = false;

void setup() {
  Serial.begin(115200);

  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW);

  BLE.begin("ESP32_Smart_Home");

  Serial.println("M11 Presence Detection Started!");
}

// Standalone M11 test. Scan in blocking batches and match one service UUID.
void loop() {
  bool residentFound = false;

  BLEScan scan = BLE.getScan();
  BLEScan::Results results = scan.startBlocking(5000);

  // Look for our registered resident
  for (const BLEAdvertisedDevice &device : results) {
    if (device.isAdvertisingService(residentUUID)) {
      residentFound = true;
      break;
    }
  }

  // Refresh the timer on a match and keep the last scene until the timeout.
  if (residentFound) {
    lastSeen = millis();
    residentSeenBefore = true;
    home = true;
  }
  else {
    if (residentSeenBefore && millis() - lastSeen >= awayTime) {
      home = false;
    }
  }

  // Control the LED based on HOME/AWAY mode
  if (home) {
    digitalWrite(ledPin, HIGH);
    Serial.println("HOME MODE - LED ON");
  }
  else {
    digitalWrite(ledPin, LOW);
    Serial.println("AWAY MODE - LED OFF");
  }

  delay(1000);
}
