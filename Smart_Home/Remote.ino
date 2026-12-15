
#define NO_LED_SEND_FEEDBACK_CODE

#include <WiFi.h>
#include <WebServer.h>
#include <IRremote.hpp>
#include <Preferences.h>
#include "Dashboard.h"

// Wi-Fi dashboard
const char* wifiName = "ESP32_Smart_Home";
const char* wifiPassword = "smart1234";

// IR connections
const int receivePin = 21;
const int sendPin = 40;

// Maximum number of devices and buttons
const int MAX_DEVICES = 5;
const int MAX_BUTTONS = 30;

WebServer server(80);
Preferences memory;

// Saved device
struct Device {
  char name[24];
  bool used;
};

// Saved IR button
struct IRButton {
  char name[24];
  int deviceIndex;
  uint16_t address;
  uint16_t command;
  bool used;
};

// Everything stored in flash memory
struct Storage {
  uint32_t magic;
  Device devices[MAX_DEVICES];
  IRButton buttons[MAX_BUTTONS];
};

Storage data;
const uint32_t MAGIC = 0x20261204;

bool learning = false;
int selectedDevice = -1;
String newButtonName = "";
unsigned long learningStarted = 0;
String statusMessage = "Ready";
unsigned long buttonRevision = 0;

// Only accept decimal slot IDs. String::toInt() treats invalid input as zero.
int slotArgument(const char* key) {
  const String value = server.arg(key);
  if (value.isEmpty() || value.length() > 2) return -1;
  int slot = 0;
  for (unsigned int i = 0; i < value.length(); i++) {
    if (value[i] < '0' || value[i] > '9') return -1;
    slot = slot * 10 + value[i] - '0';
  }
  return slot;
}

// Check device and button names
bool validName(String name) {
  if (name.length() == 0 || name.length() > 23) {
    return false;
  }

  for (int i = 0; i < name.length(); i++) {
    char c = name[i];

    if (!isAlphaNumeric(c) &&
        c != ' ' && c != '-' && c != '_') {
      return false;
    }
  }

  return true;
}

// Save everything permanently
bool saveData() {
  return memory.putBytes("data", &data, sizeof(data))
         == sizeof(data);
}

// Load saved devices and buttons
// The namespace and blob layout are shared with the standalone M12 sketch.
void loadData() {
  memory.begin("m12fresh", false);

  memset(&data, 0, sizeof(data));

  if (memory.getBytesLength("data") == sizeof(data)) {
    memory.getBytes("data", &data, sizeof(data));
  }

  if (data.magic != MAGIC) {
    memset(&data, 0, sizeof(data));
    data.magic = MAGIC;
    saveData();
  }
}

// Add a new device
void addDevice() {
  String name = server.arg("name");
  name.trim();

  if (!validName(name)) {
    server.send(400, "text/plain", "Invalid device name");
    return;
  }

  for (int i = 0; i < MAX_DEVICES; i++) {
    if (data.devices[i].used &&
        name == data.devices[i].name) {
      server.send(400, "text/plain", "Device already exists");
      return;
    }
  }

  for (int i = 0; i < MAX_DEVICES; i++) {
    if (!data.devices[i].used) {
      name.toCharArray(data.devices[i].name, 24);
      data.devices[i].used = true;

      if (saveData()) {
        server.send(200, "text/plain", "Device added!");
      } else {
        memset(&data.devices[i], 0, sizeof(Device));
        server.send(500, "text/plain", "Flash save failed");
      }
      return;
    }
  }

  server.send(400, "text/plain", "Maximum 5 devices");
}

// Send device list to the dashboard
void getDevices() {
  String json = "[";

  for (int i = 0; i < MAX_DEVICES; i++) {
    if (!data.devices[i].used) continue;

    if (json != "[") json += ",";

    json += "{\"id\":" + String(i);
    json += ",\"name\":\"" +
            String(data.devices[i].name) + "\"}";
  }

  json += "]";
  server.send(200, "application/json", json);
}

// Start learning a command
void startLearning() {
  if (learning) {
    server.send(409, "text/plain", "Already learning");
    return;
  }

  if (!server.hasArg("device")) {
    server.send(400, "text/plain", "Choose a device");
    return;
  }

  int device = slotArgument("device");
  String name = server.arg("button");
  name.trim();

  if (device < 0 || device >= MAX_DEVICES ||
      !data.devices[device].used || !validName(name)) {
    server.send(400, "text/plain", "Invalid device or button");
    return;
  }

  bool spaceAvailable = false;

  for (int i = 0; i < MAX_BUTTONS; i++) {
    if (!data.buttons[i].used ||
        (data.buttons[i].deviceIndex == device &&
         name == data.buttons[i].name)) {
      spaceAvailable = true;
      break;
    }
  }

  if (!spaceAvailable) {
    server.send(400, "text/plain", "Maximum 30 buttons");
    return;
  }

  selectedDevice = device;
  newButtonName = name;
  learning = true;
  learningStarted = millis();

  statusMessage = "Waiting for remote button...";
  server.send(200, "text/plain", statusMessage);
}

// List buttons for a selected device
void getButtons() {
  if (!server.hasArg("device")) {
    server.send(400, "text/plain", "Missing device");
    return;
  }

  int device = slotArgument("device");

  if (device < 0 || device >= MAX_DEVICES ||
      !data.devices[device].used) {
    server.send(400, "text/plain", "Invalid device");
    return;
  }

  String json = "[";

  for (int i = 0; i < MAX_BUTTONS; i++) {
    if (!data.buttons[i].used ||
        data.buttons[i].deviceIndex != device) {
      continue;
    }

    if (json != "[") json += ",";

    json += "{\"id\":" + String(i);
    json += ",\"name\":\"" +
            String(data.buttons[i].name) + "\"}";
  }

  json += "]";
  server.send(200, "application/json", json);
}

// Send a saved IR command
void sendCommand() {
  if (!server.hasArg("id")) {
    server.send(400, "text/plain", "Missing button");
    return;
  }

  int id = slotArgument("id");

  if (learning) {
    server.send(409, "text/plain", "Finish learning first");
    return;
  }

  if (id < 0 || id >= MAX_BUTTONS ||
      !data.buttons[id].used) {
    server.send(400, "text/plain", "Invalid button");
    return;
  }

  IRButton &button = data.buttons[id];

  IrSender.sendNEC(button.address, button.command, 0);
  IrReceiver.restartAfterSend();

  server.send(200, "text/plain",
              String("Sent: ") + button.name);

  Serial.println(String("Sent: ") + button.name);
}

// DELETE a saved button
void deleteButton() {
  if (learning) {
    server.send(409, "text/plain", "Finish learning first");
    return;
  }

  if (!server.hasArg("id")) {
    server.send(400, "text/plain", "Missing button");
    return;
  }

  int id = slotArgument("id");

  if (id < 0 || id >= MAX_BUTTONS ||
      !data.buttons[id].used) {
    server.send(400, "text/plain", "Invalid button");
    return;
  }

  // Keep a backup in case saving fails
  IRButton backup = data.buttons[id];

  // Delete the button from memory
  memset(&data.buttons[id], 0, sizeof(IRButton));

  if (saveData()) {
    ++buttonRevision;
    statusMessage = "Deleted: " + String(backup.name);

    Serial.println(statusMessage);
    server.send(200, "text/plain", statusMessage);
  } else {
    data.buttons[id] = backup;
    server.send(500, "text/plain", "Flash save failed");
  }
}

void setupRemote() {

  IrReceiver.begin(receivePin);
  IrSender.begin(sendPin);

  loadData();

  if (!WiFi.softAP(wifiName, wifiPassword)) {
    Serial.println("Could not start dashboard Wi-Fi");
    return;
  }

  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html; charset=utf-8", dashboardPage);
  });
  server.on("/devices", HTTP_GET, getDevices);
  server.on("/addDevice", HTTP_POST, addDevice);
  server.on("/buttons", HTTP_GET, getButtons);
  server.on("/learn", HTTP_POST, startLearning);
  server.on("/send", HTTP_POST, sendCommand);

  server.on("/delete", HTTP_POST, deleteButton);

  // One response lets the dashboard poll both presence and IR learning progress.
  server.on("/status", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    String json = "{\"presence\":\"" + String(presenceStatus());
    json += "\",\"message\":\"" + statusMessage;
    json += "\",\"revision\":" + String(buttonRevision);
    json += ",\"residentCount\":" + String(residentCount()) + "}";
    server.send(200, "application/json", json);
  });

  server.begin();

  Serial.println("Smart IR Dashboard Ready!");
  Serial.println(WiFi.softAPIP());
}

// Poll for HTTP requests and IR frames. Learning is a timed state so the
// dashboard stays available while waiting for an NEC remote button.
void updateRemote() {
  server.handleClient();

  if (IrReceiver.decode()) {
    if (learning) {
      if (IrReceiver.decodedIRData.protocol == NEC &&
          !(IrReceiver.decodedIRData.flags &
            IRDATA_FLAGS_IS_REPEAT)) {

        int slot = -1;

        // Update an existing button if present
        for (int i = 0; i < MAX_BUTTONS; i++) {
          if (data.buttons[i].used &&
              data.buttons[i].deviceIndex == selectedDevice &&
              newButtonName == data.buttons[i].name) {
            slot = i;
            break;
          }
        }

        // Otherwise use an empty slot
        if (slot == -1) {
          for (int i = 0; i < MAX_BUTTONS; i++) {
            if (!data.buttons[i].used) {
              slot = i;
              break;
            }
          }
        }

        if (slot != -1) {
          IRButton &button = data.buttons[slot];
          IRButton backup = button;

          newButtonName.toCharArray(button.name, 24);
          button.deviceIndex = selectedDevice;

          button.address =
            IrReceiver.decodedIRData.address;

          button.command =
            IrReceiver.decodedIRData.command;

          button.used = true;

          if (saveData()) {
            ++buttonRevision;
            statusMessage = "Saved: " + newButtonName;
            Serial.println(statusMessage);
          } else {
            button = backup;
            statusMessage = "Flash save failed";
          }
        }

        learning = false;
      }
      else if (!(IrReceiver.decodedIRData.flags &
                 IRDATA_FLAGS_IS_REPEAT)) {
        statusMessage = "Unsupported IR protocol (NEC only)";
      }
    }

    IrReceiver.resume();
  }

  // Stop learning after 20 seconds
  if (learning &&
      millis() - learningStarted >= 20000) {
    learning = false;
    statusMessage = "Learning timed out. Try again.";
  }
}
