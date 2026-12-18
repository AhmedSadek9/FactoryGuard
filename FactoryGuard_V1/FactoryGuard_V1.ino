
#include <OneWire.h>
#include <DallasTemperature.h>
#include <DHT.h>
#include <WiFi.h>
#include <HTTPClient.h>

// ============================================
// WiFi Configuration
// ============================================

const char* ssid = "Ahmed";
const char* password = "01023058859";

const char* serverUrl =
  "http://10.44.1.253:5000/api/readings";

// ============================================
// Sensors
// ============================================

#define ONE_WIRE_BUS 23
#define DHTPIN 13
#define DHTTYPE DHT11

// ============================================
// LEDs
// ============================================

#define GREEN_LED 25
#define YELLOW_LED 26
#define RED_LED 27

// ============================================
// Motor Driver L298N
// ============================================

#define IN1 19
#define IN2 32

// ============================================
// Buzzer Disabled
// ============================================

#define BUZZER 18

// ============================================
// Sensor Objects
// ============================================

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);
DHT dht(DHTPIN, DHTTYPE);

// ============================================
// Demo Thresholds
// ============================================

const float WARNING_TEMP = 28.0;
const float CRITICAL_TEMP = 30.0;

// ============================================
// Variables
// ============================================

float motorTemp = NAN;
float ambientTemp = NAN;
float humidity = NAN;

String machineStatus = "STARTING";

bool motorRunning = false;
bool shutdownLatched = false;

// ============================================
// WiFi Connection
// ============================================

void connectWiFi() {

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  WiFi.setAutoReconnect(true);

  Serial.println("Connecting to WiFi...");
}

// ============================================
// Motor Control
// ============================================

void motorON() {

  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);

  motorRunning = true;
}

void motorOFF() {

  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);

  motorRunning = false;
}

// ============================================
// Read Sensors
// ============================================

void readSensors() {

  sensors.requestTemperatures();

  motorTemp = sensors.getTempCByIndex(0);
  ambientTemp = dht.readTemperature();
  humidity = dht.readHumidity();

  // Validate DS18B20 reading

  if (!isfinite(motorTemp) ||
      motorTemp == DEVICE_DISCONNECTED_C ||
      motorTemp < -55 ||
      motorTemp > 125) {

    motorTemp = NAN;
  }
}

// ============================================
// Machine Status
// ============================================

void checkStatus() {

  if (isnan(motorTemp)) {

    machineStatus = "SENSOR ERROR";
    shutdownLatched = true;

  } else if (motorTemp >= CRITICAL_TEMP) {

    machineStatus = "CRITICAL";
    shutdownLatched = true;

  } else if (shutdownLatched) {

    machineStatus = "SHUTDOWN LATCHED";

  } else if (motorTemp >= WARNING_TEMP) {

    machineStatus = "WARNING";

  } else {

    machineStatus = "NORMAL";
  }
}

// ============================================
// Control LEDs and Motor
// ============================================

void updateOutputs() {

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(YELLOW_LED, LOW);
  digitalWrite(RED_LED, LOW);
  digitalWrite(BUZZER, LOW);

  if (machineStatus == "NORMAL") {

    digitalWrite(GREEN_LED, HIGH);

    motorON();

  } else if (machineStatus == "WARNING") {

    digitalWrite(YELLOW_LED, HIGH);

    motorON();

  } else if (machineStatus == "SENSOR ERROR") {

    digitalWrite(YELLOW_LED, HIGH);
    digitalWrite(RED_LED, HIGH);

    motorOFF();

  } else {

    digitalWrite(RED_LED, HIGH);

    motorOFF();
  }
}

// ============================================
// Serial Monitor
// ============================================

void printData() {

  Serial.println("========================");
  Serial.println("FactoryGuard System");
  Serial.println("========================");

  // Motor temperature

  Serial.print("Motor Temperature: ");

  if (isnan(motorTemp)) {

    Serial.println("Sensor Error");

  } else {

    Serial.print(motorTemp, 2);
    Serial.println(" C");
  }

  // Ambient temperature

  Serial.print("Ambient Temperature: ");

  if (isnan(ambientTemp)) {

    Serial.println("Sensor Error");

  } else {

    Serial.print(ambientTemp, 2);
    Serial.println(" C");
  }

  // Humidity

  Serial.print("Humidity: ");

  if (isnan(humidity)) {

    Serial.println("Sensor Error");

  } else {

    Serial.print(humidity, 2);
    Serial.println(" %");
  }

  // Pending components

  Serial.println("Vibration: PENDING");
  Serial.println("Buzzer: DISABLED");

  // Machine status

  Serial.print("Machine Status: ");
  Serial.println(machineStatus);

  // Motor status

  Serial.print("Motor Command: ");
  Serial.println(motorRunning ? "ON" : "OFF");

  // Automatic shutdown

  Serial.print("Automatic Shutdown: ");
  Serial.println(
    shutdownLatched ? "ACTIVE" : "INACTIVE"
  );

  if (shutdownLatched) {

    Serial.println(
      "Reset required after inspection and cooling"
    );
  }

  // WiFi status

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WiFi: CONNECTED");

    Serial.print("ESP32 IP: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("WiFi: DISCONNECTED");
  }
}

// ============================================
// Send Real Data to Backend
// ============================================

void sendData() {

  // Check WiFi connection

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println(
      "Upload skipped: WiFi disconnected"
    );

    return;
  }

  // Validate DHT11 readings only.
  // Motor temperature can be null.

  if (!isfinite(ambientTemp) ||
      !isfinite(humidity) ||
      ambientTemp < -20 ||
      ambientTemp > 80 ||
      humidity < 0 ||
      humidity > 100) {

    Serial.println(
      "Upload skipped: DHT11 sensor error"
    );

    return;
  }

  HTTPClient http;

  http.setConnectTimeout(1000);
  http.setTimeout(1000);

  if (!http.begin(serverUrl)) {

    Serial.println("HTTP initialization failed");

    return;
  }

  http.addHeader(
    "Content-Type",
    "application/json"
  );

  // ==========================================
  // Build JSON Payload
  // ==========================================

  String json = "{";

  // Motor temperature

  json += "\"temperature\":";

  if (!isfinite(motorTemp)) {

    json += "null";

  } else {

    json += String(motorTemp, 2);
  }

  // Vibration sensor unavailable

  json += ",\"vibration\":null";

  // Ambient temperature

  json += ",\"ambient_temperature\":";
  json += String(ambientTemp, 2);

  // Humidity

  json += ",\"humidity\":";
  json += String(humidity, 2);

  // Motor command

  json += ",\"motor_running\":";
  json += (motorRunning ? "true" : "false");

  // Automatic shutdown

  json += ",\"shutdown_latched\":";
  json += (shutdownLatched ? "true" : "false");

  json += "}";

  // ==========================================
  // Send HTTP POST Request
  // ==========================================

  Serial.print("Sending JSON: ");
  Serial.println(json);

  int httpCode = http.POST(json);

  Serial.print("HTTP Response: ");
  Serial.println(httpCode);

  if (httpCode == 201) {

    Serial.println("DATA SENT SUCCESSFULLY");

  } else {

    Serial.println("Data upload failed");

    if (httpCode > 0) {

      Serial.print("Server Response: ");
      Serial.println(http.getString());

    } else {

      Serial.print("HTTP Error: ");
      Serial.println(http.errorToString(httpCode));
    }
  }

  http.end();
}

// ============================================
// Setup
// ============================================

void setup() {

  Serial.begin(115200);

  // LEDs

  pinMode(GREEN_LED, OUTPUT);
  pinMode(YELLOW_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  // Buzzer

  pinMode(BUZZER, OUTPUT);

  // Motor driver

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);

  // Initial output states

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(YELLOW_LED, LOW);
  digitalWrite(RED_LED, LOW);
  digitalWrite(BUZZER, LOW);

  // Keep motor OFF during startup

  motorOFF();

  // Initialize sensors

  sensors.begin();
  dht.begin();

  // Initialize WiFi

  connectWiFi();

  Serial.println("========================");
  Serial.println("FactoryGuard Starting...");
  Serial.println("Hardware Monitoring Enabled");
  Serial.println("Automatic Protection Enabled");
  Serial.println("Backend Integration Enabled");
  Serial.println("========================");

  delay(2000);
}

// ============================================
// Main Loop
// ============================================

void loop() {

  readSensors();

  checkStatus();

  updateOutputs();

  printData();

  sendData();

  Serial.println("========================");

  delay(2000);
}
