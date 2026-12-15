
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

void setup() {
  Serial.begin(115200);

  pinMode(REED_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  Serial.println("E6 Door Alert Started");
}

// Standalone E6 test. Time the opening and pulse the buzzer while the door stays open.
void loop() {
  unsigned long now = millis();
  // An open reed switch lets the internal pull-up bring the input HIGH.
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

      unsigned long interval =
          buzzerOn ? BEEP_ON_TIME : BEEP_OFF_TIME;

      if (now - lastBeepChange >= interval) {
        buzzerOn = !buzzerOn;
        digitalWrite(BUZZER_PIN, buzzerOn ? HIGH : LOW);
        lastBeepChange = now;
      }
    }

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

  delay(10);
}
