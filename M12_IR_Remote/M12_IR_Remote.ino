
#define NO_LED_SEND_FEEDBACK_CODE

#include <WiFi.h>
#include <WebServer.h>
#include <IRremote.hpp>
#include <Preferences.h>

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

  int device = server.arg("device").toInt();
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

  int device = server.arg("device").toInt();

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

  int id = server.arg("id").toInt();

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

  int id = server.arg("id").toInt();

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
    statusMessage = "Deleted: " + String(backup.name);

    Serial.println(statusMessage);
    server.send(200, "text/plain", statusMessage);
  } else {
    data.buttons[id] = backup;
    server.send(500, "text/plain", "Flash save failed");
  }
}

// Dashboard HTML
void showDashboard() {
  String page = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport"
      content="width=device-width, initial-scale=1">

<title>Smart IR Remote</title>

<style>
body {
  font-family: Arial, sans-serif;
  background: #eef1f5;
  margin: 0;
  padding: 20px;
  text-align: center;
}

h1 {
  color: #23304a;
}

.card {
  background: white;
  padding: 20px;
  border-radius: 14px;
  max-width: 450px;
  margin: 15px auto;
}

input, select {
  box-sizing: border-box;
  width: 90%;
  padding: 12px;
  margin: 7px;
  border: 1px solid #ccc;
  border-radius: 8px;
  font-size: 16px;
}

button {
  background: #26364f;
  color: white;
  border: none;
  border-radius: 9px;
  padding: 13px 18px;
  margin: 6px;
  cursor: pointer;
  font-size: 16px;
}

.learn {
  background: #7c3aed;
}

.add {
  background: #16803c;
}

.delete {
  background: #dc2626;
  font-size: 13px;
  padding: 10px 12px;
}

.buttonRow {
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
  margin: 8px 0;
}

#status {
  color: #26364f;
  font-weight: bold;
}
</style>
</head>

<body>
<h1>Smart IR Remote</h1>

<div class="card">
  <h2>My Devices</h2>

  <select id="deviceList" onchange="loadButtons()">
    <option value="">Select a device</option>
  </select>

  <h3>Add New Device</h3>

  <input id="deviceName" placeholder="e.g. LED Lights">

  <br>

  <button class="add" onclick="addDevice()">
    + Add Device
  </button>
</div>

<div class="card" id="remoteCard" style="display:none">
  <h2 id="selectedName">Remote</h2>

  <h3>Saved Buttons</h3>

  <div id="buttons"></div>

  <hr>

  <h3>Learn New Button</h3>

  <input id="buttonName" placeholder="e.g. POWER">

  <br>

  <button class="learn" onclick="learnButton()">
    Learn Command
  </button>

  <p>Press the matching button on your original remote.</p>
</div>

<div class="card">
  <p id="status">Ready</p>
</div>

<script>
const statusBox = document.getElementById("status");
const deviceList = document.getElementById("deviceList");

let lastStatus = "Ready";

// Send a request to ESP32
async function post(path, values) {
  try {
    const response = await fetch(path, {
      method: "POST",
      body: new URLSearchParams(values)
    });

    const text = await response.text();
    statusBox.textContent = text;

    return response.ok;
  } catch (error) {
    statusBox.textContent = "Connection error";
    return false;
  }
}

// Load available devices
async function loadDevices() {
  const response = await fetch("/devices");
  const devices = await response.json();

  deviceList.replaceChildren();
  deviceList.add(new Option("Select a device", ""));

  devices.forEach(device => {
    deviceList.add(new Option(device.name, device.id));
  });

  loadButtons();
}

// Add a device
async function addDevice() {
  const name = document.getElementById("deviceName")
                       .value.trim();

  if (!name) return;

  const success = await post("/addDevice", {name});

  if (success) {
    document.getElementById("deviceName").value = "";
    await loadDevices();

    for (const option of deviceList.options) {
      if (option.text === name) {
        deviceList.value = option.value;
        break;
      }
    }

    await loadButtons();
  }
}

// Display saved buttons
async function loadButtons() {
  const device = deviceList.value;
  const card = document.getElementById("remoteCard");

  if (device === "") {
    card.style.display = "none";
    return;
  }

  card.style.display = "block";

  document.getElementById("selectedName").textContent =
    deviceList.selectedOptions[0].text;

  const response = await fetch("/buttons?device=" + device);
  const buttons = await response.json();

  const container = document.getElementById("buttons");
  container.replaceChildren();

  if (buttons.length === 0) {
    container.textContent = "No buttons learned yet.";
  }

  buttons.forEach(item => {
    const row = document.createElement("div");
    row.className = "buttonRow";

    // Button that sends the IR command
    const sendButton = document.createElement("button");
    sendButton.textContent = item.name;
    sendButton.onclick = () => sendCommand(item.id);

    // Delete button
    const deleteBtn = document.createElement("button");
    deleteBtn.textContent = "Delete";
    deleteBtn.className = "delete";

    deleteBtn.onclick = async () => {
      const confirmed = confirm(
        "Delete " + item.name + "?"
      );

      if (!confirmed) return;

      const success = await post("/delete", {
        id: item.id
      });

      if (success) {
        await loadButtons();
      }
    };

    row.appendChild(sendButton);
    row.appendChild(deleteBtn);

    container.appendChild(row);
  });
}

// Start learning
async function learnButton() {
  const device = deviceList.value;
  const name = document.getElementById("buttonName")
                       .value.trim();

  if (!device || !name) {
    statusBox.textContent =
      "Choose a device and enter a button name";
    return;
  }

  await post("/learn", {device, button: name});
}

// Send a learned command
async function sendCommand(id) {
  await post("/send", {id});
}

// Check learning status
setInterval(async () => {
  try {
    const response = await fetch("/status");
    const text = await response.text();

    if (text !== lastStatus) {
      lastStatus = text;

      if (text.startsWith("Saved:")) {
        statusBox.textContent = text;
        await loadButtons();
      }
      else if (text.startsWith("Waiting") ||
               text.startsWith("Learning timed out") ||
               text.startsWith("Unsupported") ||
               text.startsWith("Flash save failed") ||
               text.startsWith("Deleted:")) {
        statusBox.textContent = text;
      }
    }
  } catch (error) {
    // Ignore temporary connection losses
  }
}, 1500);

loadDevices();
</script>
</body>
</html>
)rawliteral";

  server.send(200, "text/html", page);
}

void setup() {
  Serial.begin(115200);

  IrReceiver.begin(receivePin);
  IrSender.begin(sendPin);

  loadData();

  WiFi.softAP(wifiName, wifiPassword);

  server.on("/", HTTP_GET, showDashboard);
  server.on("/devices", HTTP_GET, getDevices);
  server.on("/addDevice", HTTP_POST, addDevice);
  server.on("/buttons", HTTP_GET, getButtons);
  server.on("/learn", HTTP_POST, startLearning);
  server.on("/send", HTTP_POST, sendCommand);

  // New DELETE route
  server.on("/delete", HTTP_POST, deleteButton);

  server.on("/status", HTTP_GET, []() {
    server.send(200, "text/plain", statusMessage);
  });

  server.begin();

  Serial.println("Smart IR Dashboard Ready!");
  Serial.println(WiFi.softAPIP());
}

// Standalone M12 test. Keep serving the dashboard while waiting for a remote frame.
void loop() {
  server.handleClient();

  // Learn the first complete NEC frame and ignore repeated frames from a held key.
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
