# ESP32 Smart Home

CSEN701 Smart Home Project using one ESP32-S3. Open [Smart_Home/Smart_Home.ino](Smart_Home/Smart_Home.ino) to run E6, M11 and M12 together. The individual feature folders contain the standalone sketches.

## Build and wire

Select **ESP32S3 Dev Module** in Arduino IDE with the **esp32 by Espressif Systems 4.0.0** board package and **Arduino-IRremote 4.x** installed. Keep the existing circuit wiring for each feature and tie all grounds together.

| Feature | Connection | ESP32-S3 GPIO |
| --- | --- | --- |
| E6 | Reed switch, other side to GND | 12 |
| E6 | Alarm LED | 16 |
| E6 | Buzzer | 17 |
| M11 | Presence LED | 18 |
| M12 | IR receiver signal | 21 |
| M12 | IR transmitter signal | 40 |

The reed input uses an internal pull-up. A HIGH reading starts the 10-second door-open timer. Use series resistors for the LEDs and keep all signals entering the ESP32-S3 within 3.3 V.

## Dashboard

1. Upload the combined sketch and connect to Wi-Fi **ESP32_Smart_Home** with password **smart1234**. Open **http://192.168.4.1/** while connected. The ESP32 prints the address in the serial monitor at 115200 baud.
2. Configure each resident’s phone or tag to advertise a distinct 128-bit BLE service UUID from [Presence.ino](Smart_Home/Presence.ino).
   - Resident 1 uses `12345678-1234-1234-1234-123456789abc`.
   - Resident 2 uses `87654321-4321-4321-4321-cba987654321`.

   The dashboard shows 0, 1, or 2 residents home. Each resident expires about 5 seconds after their last advertisement, plus the dashboard refresh delay. The Home scene and presence LED stay on as long as at least one resident is detected.
3. Add a device and select it. Enter a button name and select **Learn button**, then press the matching button on the original NEC remote within 20 seconds. Repeat for each button. Learning a name again on the same device replaces its command.
4. Select a saved button to send its IR command. Select **Delete** next to it and confirm to remove it. The ESP32 stores up to five devices and 30 buttons in flash and can read the existing M12 data on the same board if flash is preserved.

## Demo check

Hold the door open while learning an IR button and turning the BLE advertiser on or off. The door LED and buzzer should trigger after 10 seconds and stop when the door closes. Confirm that the presence indicator changes while the dashboard remains usable. Try sending and deleting the learned button, then reboot and check that the remaining buttons are still listed.
