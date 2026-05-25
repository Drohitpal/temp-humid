#include <dhtESP32-rmt.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <SH1106.h>

SH1106 display;

float temperature = 0.0;
float humidity = 0.0;

#define DOOR_PIN 17

// Debounce
int doorState = LOW;
int lastRawState = LOW;
unsigned long lastDebounceTime = 0;
#define DEBOUNCE_DELAY 50

// DHT timing
unsigned long lastDHTRead = 0;
#define DHT_INTERVAL 2000       // try every 2s
#define DHT_RETRY_INTERVAL 500  // retry faster on failure

// Display timing
unsigned long lastDisplayDraw = 0;
#define DISPLAY_REFRESH 2000  // force full redraw every 2s regardless

bool lastDoorState = false;
float lastTemp = -999;
float lastHum = -999;
bool dhtOk = false;

void updateDisplay(bool doorOpen) {
  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(0, 0);
  display.print("- Incubator Monitor -");
  display.drawLine(0, 10, 127, 10, WHITE);

  display.setCursor(0, 14);
  display.print("Temp    :");
  display.setCursor(72, 14);
  if (dhtOk) {
    display.print(temperature, 1);
    display.print(" C");
  } else {
    display.print("---");
  }

  display.setCursor(0, 28);
  display.print("Humidity:");
  display.setCursor(72, 28);
  if (dhtOk) {
    display.print(humidity, 1);
    display.print(" %");
  } else {
    display.print("---");
  }

  display.drawLine(0, 42, 127, 42, WHITE);

  display.setCursor(0, 48);
  display.print("Door    :");
  display.setCursor(72, 48);
  display.print(doorOpen ? "OPEN !" : "CLOSED");

  display.display();
}

void setup() {
  Serial.begin(115200);

  Wire.begin(21, 22);
  Wire.setClock(100000);

  display.begin(SH1106_SWITCHCAPVCC, 0x3C);

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(20, 28);
  display.print("Starting up...");
  display.display();

  pinMode(DOOR_PIN, INPUT_PULLUP);
  doorState = digitalRead(DOOR_PIN);
  lastRawState = doorState;
  lastDoorState = (doorState == HIGH);

  // Initial DHT read attempts
  delay(1000);
  for (int i = 0; i < 5; i++) {
    uint8_t error = read_dht(temperature, humidity, 4, DHT21);
    if (!error) {
      dhtOk = true;
      lastTemp = temperature;
      lastHum = humidity;
      Serial.println("Initial DHT read OK");
      break;
    }
    Serial.print("Initial DHT attempt ");
    Serial.print(i + 1);
    Serial.println(" failed, retrying...");
    delay(500);
  }

  lastDHTRead = millis();
  updateDisplay(lastDoorState);
  lastDisplayDraw = millis();

  Serial.println("All sensors starting...");
}

void loop() {
  // --- Debounced door reading ---
  int rawState = digitalRead(DOOR_PIN);
  if (rawState != lastRawState) {
    lastDebounceTime = millis();
  }
  if (millis() - lastDebounceTime > DEBOUNCE_DELAY) {
    if (rawState != doorState) {
      doorState = rawState;
      Serial.println(doorState == HIGH ? "Door: OPEN" : "Door: CLOSED");
    }
  }
  lastRawState = rawState;

  // --- DHT read ---
  unsigned long dhtWait = dhtOk ? DHT_INTERVAL : DHT_RETRY_INTERVAL;
  if (millis() - lastDHTRead >= dhtWait) {
    uint8_t error = read_dht(temperature, humidity, 4, DHT21);
    if (!error) {
      dhtOk = true;
      lastDHTRead = millis();  // only reset timer on success
      Serial.print("Temp: ");
      Serial.print(temperature);
      Serial.print(" C   Humidity: ");
      Serial.print(humidity);
      Serial.println(" %");
    } else {
      lastDHTRead = millis();  // still reset to avoid hammering
      dhtOk = false;
      Serial.print("DHT failed, error: ");
      Serial.println(error);
    }
  }

  // --- Redraw display if changed OR every 2s as recovery ---
  bool currentDoor = (doorState == HIGH);
  bool changed = (currentDoor != lastDoorState) ||
                 (temperature != lastTemp) ||
                 (humidity != lastHum);
  bool forceRefresh = (millis() - lastDisplayDraw >= DISPLAY_REFRESH);

  if (changed || forceRefresh) {
    lastDoorState = currentDoor;
    lastTemp = temperature;
    lastHum = humidity;
    lastDisplayDraw = millis();
    updateDisplay(currentDoor);
  }
}