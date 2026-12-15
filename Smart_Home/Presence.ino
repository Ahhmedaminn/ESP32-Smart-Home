#include <BLE.h>
#include <atomic>
#include <climits>

// Each registered service UUID has its own last-seen time. The BLE callback
// writes it and the Arduino loop reads it, so the timestamp is atomic.
struct Resident {
  explicit Resident(const char* serviceUuid) : uuid(serviceUuid) {}

  const BLEUUID uuid;
  std::atomic<unsigned long> lastSeen{0};
};

// Configure each phone to advertise one of these service UUIDs.
Resident residents[] = {
  Resident("12345678-1234-1234-1234-123456789abc"),
  Resident("87654321-4321-4321-4321-cba987654321"),
};

const int presenceLedPin = 18;
const unsigned long awayTime = 5000;
const unsigned long scanDuration = 5000;

BLEScan residentScan;
unsigned int residentsHome = 0;
bool firstScanFinished = false;
bool scanStarted = false;
unsigned long nextScanAt = 0;

void setupPresence() {
  pinMode(presenceLedPin, OUTPUT);
  digitalWrite(presenceLedPin, LOW);

  BLE.begin("ESP32_Smart_Home");
  residentScan = BLE.getScan();
  if (!residentScan) {
    Serial.println("Could not start BLE presence detection");
    return;
  }
  residentScan.setActiveScan(true);
  // Identical advertisements still refresh the resident’s timeout.
  residentScan.setFilterDuplicates(false);
  residentScan.setInterval(100);
  residentScan.setWindow(50);
  residentScan.onResult([](const BLEAdvertisedDevice &device) {
    for (Resident &resident : residents) {
      if (device.isAdvertisingService(resident.uuid)) {
        const unsigned long now = millis();
        // Keep zero available as the sentinel when millis() wraps around.
        resident.lastSeen.store(now == 0 ? ULONG_MAX : now);
      }
    }
  });
}

void updatePresence() {
  if (!residentScan) return;

  if (!residentScan.isScanning() && static_cast<int32_t>(millis() - nextScanAt) >= 0) {
    if (scanStarted) firstScanFinished = true;
    scanStarted = residentScan.start(scanDuration) == BTStatus::OK;
    nextScanAt = millis() + (scanStarted ? scanDuration : 1000);
  }

  // A resident is home until their last advertisement is older than awayTime.
  unsigned int count = 0;
  for (Resident &resident : residents) {
    unsigned long lastSeen = resident.lastSeen.load();
    if (lastSeen == 0) continue;

    if (millis() - lastSeen < awayTime) {
      ++count;
    } else {
      // Keep any fresh sighting published by the BLE callback.
      resident.lastSeen.compare_exchange_strong(lastSeen, 0);
    }
  }

  // The presence LED represents the Home scene while either resident is home.
  if (count != residentsHome) {
    residentsHome = count;
    digitalWrite(presenceLedPin, count > 0 ? HIGH : LOW);
    Serial.printf("Residents home: %u\n", count);
  }
}

unsigned int residentCount() {
  return residentsHome;
}

const char* presenceStatus() {
  if (!residentScan || (!scanStarted && !firstScanFinished)) return "Unavailable";
  if (residentCount() > 0) return "Home";
  return firstScanFinished ? "Away" : "Scanning";
}
