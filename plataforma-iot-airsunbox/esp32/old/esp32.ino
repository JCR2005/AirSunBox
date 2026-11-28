#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <DHT.h>

// ============================================================
// CONFIGURACION
// ============================================================

#define VERSION "ESP32 AirSunBox v1.0"

#define WIFI_SSID "A25"
#define WIFI_PASS "12345678"

const char* API_URL =
"https://torchless-unpiteously-raphael.ngrok-free.dev/api/dots/459a0a3d912fe05514c7e235dc67b0dd9e7e3417e762242d";

// ============================================================
// PINES
// ============================================================

#define DHTPIN      14
#define DHTTYPE     DHT11

#define MQ7_PIN     32
#define MQ135_PIN   33
#define MQ131_PIN   34
#define MQ136_PIN   35

#define PMS_RX_PIN 25
#define PMS_TX_PIN 26

// ============================================================
// TIEMPOS
// ============================================================

#define SENSOR_INTERVAL     10000
#define DHT_READ_INTERVAL    3000

// ============================================================
// OBJETOS
// ============================================================

DHT dht(DHTPIN, DHTTYPE);
HardwareSerial pmsSerial(2);

// ============================================================
// VARIABLES
// ============================================================

unsigned long prevSensorMillis = 0;
unsigned long prevDhtMillis = 0;

float temperatura = 0.0;
float humedad = 0.0;

int adc_mq7 = 0;
int adc_mq135 = 0;
int adc_mq131 = 0;
int adc_mq136 = 0;

float ppm_nh3 = 0.0;
float ppm_nox = 0.0;
float ppm_co2 = 0.0;
float ppm_so2 = 0.0;

struct PMSData {
  uint16_t pm1_0 = 0;
  uint16_t pm2_5 = 0;
  uint16_t pm10_0 = 0;
  bool valid = false;
};

PMSData pmsData;

// ============================================================
// WIFI
// ============================================================

void connectToWiFi() {

  Serial.print("Conectando WiFi");

  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WiFi OK");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("ERROR WIFI");
  }
}

// ============================================================
// DHT
// ============================================================

bool readDHT() {

  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (isnan(h) || isnan(t))
    return false;

  humedad = h;
  temperatura = t;

  return true;
}

// ============================================================
// MQ135
// ============================================================

void calculateMQ135Gases(int adc_value) {

  float voltaje =
      adc_value * (3.3f / 4095.0f);

  ppm_nh3 =
      constrain(voltaje * 10.0f, 0.0f, 200.0f);

  ppm_nox =
      constrain(voltaje * 15.0f, 0.0f, 300.0f);

  ppm_co2 =
      constrain(
          350.0f + (voltaje * 1000.0f),
          350.0f,
          10000.0f
      );
}

// ============================================================
// MQ136
// ============================================================

float calculateMQ136SO2(int adc_value) {

  float voltaje =
      adc_value * (3.3f / 4095.0f);

  float ppm =
      voltaje * 40.0f;

  return constrain(ppm, 0.0f, 200.0f);
}

// ============================================================
// MQ
// ============================================================

void readMQSensors() {

  adc_mq7   = analogRead(MQ7_PIN);
  adc_mq135 = analogRead(MQ135_PIN);
  adc_mq131 = analogRead(MQ131_PIN);
  adc_mq136 = analogRead(MQ136_PIN);

  calculateMQ135Gases(adc_mq135);

  ppm_so2 =
      calculateMQ136SO2(adc_mq136);
}

// ============================================================
// PMS5003
// ============================================================

bool readPMSData() {

  const unsigned long timeout = 3000;

  unsigned long startTime = millis();

  uint8_t rx_buffer[32];

  int index = 0;

  while (millis() - startTime < timeout) {

    while (pmsSerial.available()) {

      uint8_t c = pmsSerial.read();

      if (index == 0 && c != 0x42)
        continue;

      if (index == 1 && c != 0x4D) {

        index = 0;
        continue;
      }

      if (index < 32)
        rx_buffer[index++] = c;

      if (index == 32) {

        uint16_t checksum = 0;

        for (int i = 0; i < 30; i++)
          checksum += rx_buffer[i];

        uint16_t receivedChecksum =
            (rx_buffer[30] << 8) |
            rx_buffer[31];

        if (checksum == receivedChecksum) {

          pmsData.pm1_0 =
              (rx_buffer[4] << 8) |
              rx_buffer[5];

          pmsData.pm2_5 =
              (rx_buffer[6] << 8) |
              rx_buffer[7];

          pmsData.pm10_0 =
              (rx_buffer[8] << 8) |
              rx_buffer[9];

          pmsData.valid = true;

          return true;
        }

        break;
      }
    }
  }

  pmsData.valid = false;

  return false;
}

// ============================================================
// HTTP
// ============================================================

bool sendDataHTTP() {

  float ppm_co =
      adc_mq7 *
      (3.3f / 4095.0f) *
      20.0f;

  float ppm_o3 =
      adc_mq131 *
      (3.3f / 4095.0f) *
      10.0f;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;

  if (!http.begin(client, API_URL)) {

    Serial.println("No pudo iniciar HTTP");
    return false;
  }

  http.setTimeout(15000);

  http.addHeader(
      "Content-Type",
      "application/json"
  );

  char payload[600];

  snprintf(
      payload,
      sizeof(payload),
      "{"
      "\"temperatura\":%.1f,"
      "\"humedad\":%.1f,"
      "\"co\":%.1f,"
      "\"o3\":%.1f,"
      "\"no2\":%d,"
      "\"nh3\":%.1f,"
      "\"nox\":%.1f,"
      "\"co2\":%.1f,"
      "\"pm1\":%d,"
      "\"pm25\":%d,"
      "\"pm10\":%d,"
      "\"so2\":%.1f"
      "}",
      temperatura,
      humedad,
      ppm_co,
      ppm_o3,
      adc_mq135,
      ppm_nh3,
      ppm_nox,
      ppm_co2,
      pmsData.valid ? pmsData.pm1_0 : 0,
      pmsData.valid ? pmsData.pm2_5 : 0,
      pmsData.valid ? pmsData.pm10_0 : 0,
      ppm_so2
  );

  Serial.println();
  Serial.println("================================");
  Serial.println(payload);

  int httpCode = http.POST(payload);

  Serial.print("HTTP CODE: ");
  Serial.println(httpCode);

  if (httpCode > 0) {

    String response =
        http.getString();

    Serial.println(response);
  }

  Serial.println("================================");

  http.end();

  return (
      httpCode >= 200 &&
      httpCode < 300
  );
}

// ============================================================
// SETUP
// ============================================================

void setup() {

  Serial.begin(115200);

  Serial.println();
  Serial.println(VERSION);

  analogReadResolution(12);

  dht.begin();

  pmsSerial.begin(
      9600,
      SERIAL_8N1,
      PMS_RX_PIN,
      PMS_TX_PIN
  );

  connectToWiFi();

  readDHT();
}

// ============================================================
// LOOP
// ============================================================

void loop() {

  unsigned long currentMillis =
      millis();

  if (WiFi.status() != WL_CONNECTED)
    connectToWiFi();

  if (
      currentMillis -
      prevDhtMillis >=
      DHT_READ_INTERVAL
  ) {

    prevDhtMillis =
        currentMillis;

    readDHT();
  }

  if (
      currentMillis -
      prevSensorMillis >=
      SENSOR_INTERVAL
  ) {

    prevSensorMillis =
        currentMillis;

    Serial.println();
    Serial.println(
        "--- NUEVO CICLO ---"
    );

    readMQSensors();

    readPMSData();

    sendDataHTTP();
  }
}