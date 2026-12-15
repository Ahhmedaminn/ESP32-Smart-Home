const int REED_PIN = 12;
const int LED_PIN = 16;
const int BUZZER_PIN = 17;

const unsigned long OPEN_TIMEOUT = 10000; // 10 seconds

const unsigned long BEEP_ON_TIME = 200;
const unsigned long BEEP_OFF_TIME = 500;

unsigned long doorOpenedAt = 0;
unsigned long lastBeepChange = 0;

bool wasDoorOpen = false;
bool alarmActive = false;
bool buzzerOn = false;

void setupDoorAlert() {
  pinMode(REED_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  Serial.println("E6 Door Alert Started");
}

// E6 reads HIGH when the reed switch opens and the internal pull-up takes over.
void updateDoorAlert() {
  unsigned long now = millis();
  bool doorOpen = (digitalRead(REED_PIN) == HIGH);

  if (doorOpen) {
    if (!wasDoorOpen) {
      doorOpenedAt = now;
      wasDoorOpen = true;
      Serial.println("Door opened - Timer started");
    }

    if (now - doorOpenedAt >= OPEN_TIMEOUT) {
      digitalWrite(LED_PIN, HIGH);

      if (!alarmActive) {
        alarmActive = true;
        buzzerOn = true;
        lastBeepChange = now;
        digitalWrite(BUZZER_PIN, HIGH);
        Serial.println("ALERT: Door left open!");
      }

      // Alternate the buzzer on and off without pausing sensor reads.
      unsigned long interval =
          buzzerOn ? BEEP_ON_TIME : BEEP_OFF_TIME;

      if (now - lastBeepChange >= interval) {
        buzzerOn = !buzzerOn;
        digitalWrite(BUZZER_PIN, buzzerOn ? HIGH : LOW);
        lastBeepChange = now;
      }
    }

  // Closing the door silences the outputs and resets the timer for the next opening.
  } else {
    digitalWrite(LED_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);

    if (wasDoorOpen) {
      Serial.println("Door closed - Timer reset");
    }

    wasDoorOpen = false;
    alarmActive = false;
    buzzerOn = false;
  }

}

// Keep the door alarm responsive while HTTP and IR run on the Arduino loop.
void doorAlarmTask(void *) {
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    updateDoorAlert();
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(10));
  }
}
