#pragma once

// Serve the complete dashboard from flash so it works over the ESP32 access point.
static const char dashboardPage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport"
      content="width=device-width, initial-scale=1">

<title>Smart Home</title>

<style>
:root {
  color-scheme: dark;
  color: #ebf3ee;
  background: #101914;
  font: 16px system-ui, sans-serif;
}
* { box-sizing: border-box; }
body { margin: 0; padding: 28px 16px; }
main { max-width: 720px; margin: auto; }
h1 { margin: 0 0 20px; font-size: clamp(2.2rem, 8vw, 3.5rem); letter-spacing: -.05em; }
h2, h3 { margin: 0 0 12px; }
.card {
  padding: clamp(16px, 4vw, 28px);
  border: 1px solid #33473b;
  border-radius: 18px;
  background: #1a2820;
  margin-bottom: 14px;
}
.presence { display: flex; align-items: center; justify-content: space-between; gap: 12px; }
.presence h2 { margin: 0; font-size: 1rem; }
#presence { padding: 7px 12px; border-radius: 999px; background: #34443b; }
#presence[data-state="Home"] { background: #bbf7c8; color: #15291b; }
#presence[data-state="Away"] { background: #f7d9a8; color: #352913; }
label { display: block; font-weight: 600; margin-bottom: 6px; }
input, select, button { font: inherit; border-radius: 8px; padding: 10px 12px; min-height: 44px; }
input, select { background: #101914; border: 1px solid #587064; color: inherit; width: 100%; }
button { border: 1px solid transparent; background: #bbf7c8; color: #15291b; font-weight: 700; cursor: pointer; }
button:hover { filter: brightness(1.12); }
button:focus-visible, input:focus-visible, select:focus-visible { outline: 2px solid #f7d9a8; outline-offset: 3px; }
.controls, .buttonRow { display: flex; gap: 8px; margin: 8px 0; }
.controls { flex-wrap: wrap; }
.controls input { flex: 1 1 180px; }
.buttonRow > button:first-child { flex: 1; text-align: left; }
.delete { border-color: #785855; color: #ffc9c3; background: transparent; }
hr { border: 0; border-top: 1px solid #33473b; margin: 22px 0; }
p, #buttons { color: #bdcec3; }
#status, .hint { margin: 0; }
</style>
</head>

<body>
<main>
<h1>Smart Home</h1>
<section class="card presence" aria-labelledby="presenceLabel">
  <div>
    <h2 id="presenceLabel">Resident presence</h2>
    <div id="residentCount" role="status" hidden></div>
  </div>
  <strong id="presence" role="status">Connecting</strong>
</section>
<section class="card">
  <h2>IR Devices</h2>
  <label for="deviceList">Select a device</label>
  <select id="deviceList" onchange="loadButtons()">
    <option value="">Select a device</option>
  </select>
  <hr>
  <form onsubmit="event.preventDefault(); addDevice()">
    <label for="deviceName">New device name</label>
    <div class="controls">
      <input id="deviceName" placeholder="e.g. TV" maxlength="23" required>
      <button>Add device</button>
    </div>
  </form>
</section>
<section class="card" id="remoteCard" hidden>
  <h2 id="selectedName">Remote</h2>
  <h3>Saved buttons</h3>
  <div id="buttons"></div>
  <hr>
  <form onsubmit="event.preventDefault(); learnButton()">
    <label for="buttonName">New button name</label>
    <div class="controls">
      <input id="buttonName" placeholder="e.g. Power" maxlength="23" required>
      <button>Learn button</button>
    </div>
    <p class="hint">After selecting Learn button, press the matching button on your NEC remote.</p>
  </form>
</section>
<section class="card">
  <p id="status" role="status">Ready</p>
</section>
</main>

<script>
const statusBox = document.getElementById("status");
const deviceList = document.getElementById("deviceList");

const presence = document.getElementById("presence");
const residentCount = document.getElementById("residentCount");
let lastStatus = "Ready";
let lastRevision;
let buttonRequest = 0;

async function getJSON(path) {
  const response = await fetch(path, {cache: "no-store", signal: AbortSignal.timeout(4000)});
  if (!response.ok) throw new Error(await response.text());
  return response.json();
}

// Send a request to ESP32
async function post(path, values) {
  try {
    const response = await fetch(path, {
      method: "POST",
      signal: AbortSignal.timeout(4000),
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
async function loadDevices(selectedName) {
  const devices = await getJSON("/devices");

  deviceList.replaceChildren();
  deviceList.add(new Option("Select a device", ""));

  devices.forEach(device => {
    deviceList.add(new Option(device.name, device.id, false, device.name === selectedName));
  });

  await loadButtons();
}

// Add a device
async function addDevice() {
  const name = document.getElementById("deviceName")
                       .value.trim();

  if (!name) return;

  const success = await post("/addDevice", {name});

  if (success) {
    document.getElementById("deviceName").value = "";
    await loadDevices(name).catch(showError);
  }
}

// Display saved buttons
async function loadButtons() {
  const device = deviceList.value;
  const card = document.getElementById("remoteCard");

  const request = ++buttonRequest;
  card.hidden = device === "";
  const container = document.getElementById("buttons");
  container.replaceChildren();
  if (card.hidden) return;
  document.getElementById("selectedName").textContent =
    deviceList.selectedOptions[0].text;

  let buttons;
  try {
    buttons = await getJSON("/buttons?device=" + device);
  } catch (error) {
    if (request === buttonRequest) showError(error);
    return;
  }
  if (request !== buttonRequest) return;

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
    deleteBtn.setAttribute("aria-label", "Delete " + item.name);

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

function showError(error) {
  statusBox.textContent = error.message || "Connection error";
}

async function pollStatus() {
  try {
    const status = await getJSON("/status");
    presence.textContent = status.presence;
    presence.dataset.state = status.presence;
    residentCount.hidden = status.presence !== "Home" && status.presence !== "Away";
    const count = status.residentCount;
    const label = count === 1 ? "resident" : "residents";
    const summary = count + " " + label + " home";
    if (residentCount.textContent !== summary) residentCount.textContent = summary;
    if (status.message !== lastStatus || status.revision !== lastRevision) {
      if (status.message !== "Ready") statusBox.textContent = status.message;
      if (status.revision !== lastRevision) await loadButtons();
      lastStatus = status.message;
      lastRevision = status.revision;
    }
  } catch (error) {
    presence.textContent = "Offline";
    presence.dataset.state = "Offline";
    residentCount.hidden = true;
  } finally {
    setTimeout(pollStatus, 1500);
  }
}

loadDevices().catch(showError);
pollStatus();
</script>
</body>
</html>
)rawliteral";
