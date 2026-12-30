#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>

const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";

#define SOIL_PIN A0
#define RELAY_PIN D5

ESP8266WebServer server(80);
LiquidCrystal_I2C lcd(0x27, 16, 2);

int soilMoisture = 0;
int moistureThreshold = 40;

float rainProbability = 0;
float averageTemperature = 0;

bool automaticMode = true;
bool pumpState = false;

String aiAdvice = "Waiting for data";

void updatePump(bool state) {
  pumpState = state;
  digitalWrite(RELAY_PIN, pumpState ? LOW : HIGH);
}

void makeDecision() {
  if (soilMoisture < moistureThreshold) {
    if (rainProbability >= 60) {
      updatePump(false);
      aiAdvice = "Rain expected. Delay watering";
    } else {
      updatePump(true);
      aiAdvice = "Soil is dry. Watering needed";
    }
  } else {
    updatePump(false);
    aiAdvice = "Soil moisture is sufficient";
  }

  if (averageTemperature >= 35 && soilMoisture < moistureThreshold) {
    aiAdvice = "High temperature. Water needed";

    if (rainProbability < 60) {
      updatePump(true);
    }
  }
}

void addCorsHeaders() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void handleStatus() {
  StaticJsonDocument<512> doc;

  doc["soilMoisture"] = soilMoisture;
  doc["rainProbability"] = rainProbability;
  doc["averageTemperature"] = averageTemperature;
  doc["mode"] = automaticMode ? "AUTO" : "MANUAL";
  doc["pump"] = pumpState ? "ON" : "OFF";
  doc["aiAdvice"] = aiAdvice;

  String response;
  serializeJson(doc, response);

  addCorsHeaders();
  server.send(200, "application/json", response);
}

void handleMode() {
  StaticJsonDocument<200> doc;

  if (deserializeJson(doc, server.arg("plain"))) {
    server.send(400, "application/json", "{\"error\""Invalid JSON\"}");
    return;
  }

  String mode = doc["mode"] | "";

  if (mode == "AUTO") {
    automaticMode = true;
    makeDecision();
  }
  else if (mode == "MANUAL") {
    automaticMode = false;
    updatePump(false);
    aiAdvice = "Manual control selected";
  }
  else {
    server.send(400, "application/json", "{\"error\""Invalid mode\"}");
    return;
  }

  addCorsHeaders();
  server.send(200, "application/json", "{\"success\":true}");
}

void handlePump() {
  if (automaticMode) {
    server.send(403, "application/json", "{\"error\""Select MANUAL mode first\"}");
    return;
  }

  StaticJsonDocument<200> doc;

  if (deserializeJson(doc, server.arg("plain"))) {
    server.send(400, "application/json", "{\"error\""Invalid JSON\"}");
    return;
  }

  String command = doc["pump"] | "";

  if (command == "ON") {
    updatePump(true);
  }
  else if (command == "OFF") {
    updatePump(false);
  }
  else {
    server.send(400, "application/json", "{\"error\""Invalid pump command\"}");
    return;
  }

  addCorsHeaders();
  server.send(200, "application/json", "{\"success\":true}");
}

void handleWeather() {
  StaticJsonDocument<300> doc;

  if (deserializeJson(doc, server.arg("plain"))) {
    server.send(400, "application/json", "{\"error\""Invalid JSON\"}");
    return;
  }

  rainProbability = doc["rainProbability"] | 0.0;
  averageTemperature = doc["averageTemperature"] | 0.0;

  rainProbability = constrain(rainProbability, 0, 100);

  if (automaticMode) {
    makeDecision();
  }

  addCorsHeaders();
  server.send(200, "application/json", "{\"success\":true}");
}

void handleOptions() {
  addCorsHeaders();
  server.send(204);
}

void setup() {
  Serial.begin(9600);

  pinMode(SOIL_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);

  updatePump(false);

  Wire.begin(D2, D1);
  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("Smart Irrigation");

  lcd.setCursor(0, 1);
  lcd.print("Connecting WiFi");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }

  lcd.clear();
  lcd.print("WiFi Connected");

  server.on("/status", HTTP_GET, handleStatus);
  server.on("/mode", HTTP_POST, handleMode);
  server.on("/pump", HTTP_POST, handlePump);
  server.on("/weather", HTTP_POST, handleWeather);

  server.on("/status", HTTP_OPTIONS, handleOptions);
  server.on("/mode", HTTP_OPTIONS, handleOptions);
  server.on("/pump", HTTP_OPTIONS, handleOptions);
  server.on("/weather", HTTP_OPTIONS, handleOptions);

  server.begin();

  Serial.println(WiFi.localIP());

  delay(1500);
  lcd.clear();
}

void loop() {
  server.handleClient();

  int sensorValue = analogRead(SOIL_PIN);

  soilMoisture = map(sensorValue, 1023, 0, 0, 100);
  soilMoisture = constrain(soilMoisture, 0, 100);

  if (automaticMode) {
    makeDecision();
  }

  lcd.setCursor(0, 0);
  lcd.print("Soil: ");
  lcd.print(soilMoisture);
  lcd.print("%       ");

  lcd.setCursor(0, 1);
  lcd.print("Pump: ");
  lcd.print(pumpState ? "ON " : "OFF");
  lcd.print(automaticMode ? " AUTO " : " MANUAL");

  delay(200);
}
