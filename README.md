# ESP32 Smart Home

A CSEN701 smart-home prototype running three features on one ESP32-S3. The board hosts a local dashboard for resident presence and IR control.

| Feature | Behavior |
| --- | --- |
| **E6 · Door/window alert** | If the reed switch stays open for 10 seconds, the alarm LED turns on and the buzzer pulses. Closing the door silences the alarm and resets the timer. |
| **M11 · BLE presence** | The ESP32 scans for two configured BLE service UUIDs and reports 0, 1, or 2 residents home. The presence LED represents the Home scene whenever at least one resident is detected. |
| **M12 · IR remote** | The dashboard adds devices, learns buttons from an NEC remote, replays saved commands, and deletes buttons. Devices and buttons persist in flash. |

## Parts and wiring

Use an ESP32-S3, a reed switch and magnet, two LEDs with series resistors, a buzzer, an IR receiver, and an IR transmitter circuit. Connect the grounds together and keep signals entering the ESP32-S3 within 3.3 V.

| Feature | Signal or component | GPIO |
| --- | --- | --- |
| E6 | Reed switch, other side to GND | 12 |
| E6 | Alarm LED | 16 |
| E6 | Buzzer | 17 |
| M11 | Presence LED | 18 |
| M12 | IR receiver signal | 21 |
| M12 | IR transmitter signal | 40 |

The reed input uses an internal pull-up. A closed switch pulls the signal LOW. An open switch reads HIGH and starts the alarm timer.

## Build and upload

1. In Arduino IDE, install **esp32 by Espressif Systems 4.0.0** in Boards Manager and **IRremote 4.7.1** in Library Manager.
2. Open [Smart_Home/Smart_Home.ino](Smart_Home/Smart_Home.ino). Select **ESP32S3 Dev Module** and the board’s USB port.
3. Upload the sketch. Leave **Erase All Flash Before Sketch Upload** disabled to retain saved IR buttons. Use **115200 baud** for the serial monitor.
4. Join Wi-Fi **ESP32_Smart_Home** with password **smart1234**, then open [http://192.168.4.1/](http://192.168.4.1/). The dashboard is served directly by the ESP32.

## Test the features

### E6 · Door/window alert

Move the magnet away from the reed switch for at least 10 seconds. Check that the LED turns on and the buzzer pulses. Bring the magnet back and check that both outputs turn off.

### M11 · BLE presence

Use a BLE advertiser such as nRF Connect on each phone. Set one **advertised 128-bit service UUID** per phone.

| Resident | BLE service UUID |
| --- | --- |
| 1 | `12345678-1234-1234-1234-123456789abc` |
| 2 | `87654321-4321-4321-4321-cba987654321` |

Start advertising on one phone and then the other. The dashboard should show **1 resident home** and then **2 residents home**. Stop advertising on each phone in turn and check that the count drops to **1** and then **0**. Each resident times out about five seconds after their last signal, plus the dashboard refresh delay. The presence LED turns off after the last resident times out. The UUIDs are configured in [Presence.ino](Smart_Home/Presence.ino).

### M12 · IR remote

1. Add a device such as **TV**, then select it.
2. Enter a button name and click **Learn button**. Point the original NEC remote at the receiver and press the corresponding button within 20 seconds.
3. After the dashboard confirms the save, point the transmitter at the appliance and click the saved button to replay it.
4. Use **Delete** next to a button to remove it. Reboot the ESP32 and check that the buttons you kept are still listed.

The firmware supports up to five devices and 30 saved buttons in total. Learning a name again on the same device replaces that saved command.

### Combined demo

Hold the door open while learning an IR command and starting or stopping BLE advertising. Confirm that the door alarm triggers after 10 seconds, the dashboard updates the resident count, and the learned IR command can be replayed.

## Repository layout

| File or directory | Purpose |
| --- | --- |
| [Smart_Home.ino](Smart_Home/Smart_Home.ino) | Initializes all three features and runs the main loop. |
| [DoorAlert.ino](Smart_Home/DoorAlert.ino) | Runs E6 on a FreeRTOS task so the alarm timer keeps running during HTTP and IR activity. |
| [Presence.ino](Smart_Home/Presence.ino) | Handles asynchronous BLE scanning and per-resident timeouts. |
| [Remote.ino](Smart_Home/Remote.ino) | Hosts the HTTP routes and handles NEC learning, replay, and flash storage. |
| [Dashboard.h](Smart_Home/Dashboard.h) | Contains the HTML, CSS, and JavaScript served by the ESP32. |
| [E6_Door_Alert](E6_Door_Alert/), [M11_BLE_Presence](M11_BLE_Presence/), [M12_IR_Remote](M12_IR_Remote/) | Standalone sketches for testing one feature at a time. |
