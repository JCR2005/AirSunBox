#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <DHT.h>
#include <time.h>
#include <string.h>
#include <math.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

// AirSunBox operational physical-sensor firmware. All sensors initialize and
// sample automatically. Inspect Serial Monitor at 115200 baud. Select DHT11 or
// DHT22 with DHT_SENSOR_TYPE. Legacy MQ linear estimates are not calibrated.
// Keep MQ analog outputs below 3.3 V and share sensor/ESP32 ground.
#define FIRMWARE_VERSION "AirSunBox ESP32 physical sensor test"

const char* WIFI_SSID = "TU_WIFI_SSID";
const char* WIFI_PASS = "TU_WIFI_PASSWORD";

const char* API_HOST = "3.134.105.128";
const uint16_t API_PORT = 443;
const char* DEVICE_TOKEN = "9d9514caec6fe66ed39a8ccd963a778667b58a8e52f6768b";

// Trusted root certificate copied from the known-working strict-TLS sketch.
const char* ROOT_CA_CERT =
"-----BEGIN CERTIFICATE-----\n"
"MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw\n"
"TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh\n"
"cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4\n"
"WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu\n"
"ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY\n"
"MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc\n"
"h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+\n"
"0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U\n"
"A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW\n"
"T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH\n"
"B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC\n"
"B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv\n"
"KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn\n"
"OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn\n"
"jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw\n"
"qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI\n"
"rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV\n"
"HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq\n"
"hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL\n"
"ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ\n"
"3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK\n"
"NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5\n"
"ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur\n"
"TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC\n"
"jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc\n"
"oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq\n"
"4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA\n"
"mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d\n"
"emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=\n"
"-----END CERTIFICATE-----\n";

// Change to DHT22 when using a DHT22 module.
#define DHT_SENSOR_TYPE DHT11

// Requested sensor wiring.
static const uint8_t MQ136_PIN = 34;  // AO
static const uint8_t MQ135_PIN = 35;  // AO
static const uint8_t MQ131_PIN = 32;  // AO
static const uint8_t MQ7_PIN   = 33;  // AO
static const uint8_t DHT_PIN   = 25;  // DATA
static const int PMS_RX_PIN = 14;    // Connect to PMS5003 TX
static const int PMS_TX_PIN = 13;    // Connect to PMS5003 RX

static const unsigned long TELEMETRY_INTERVAL_MS = 10000;
static const unsigned long PMS_STALE_INTERVAL_MS = 6000;

static const uint8_t PMS_FRAME_SIZE = 32;
static const uint16_t PMS_FRAME_LENGTH = 28;

DHT dht(DHT_PIN, DHT_SENSOR_TYPE);
HardwareSerial pmsSerial(2);

unsigned long previousTelemetryMillis = 0;
unsigned long telemetryCycleNumber = 0;

bool networkTimeReady();
void printSensorSummary(unsigned long cycleNumber);

bool dhtReadingValid = false;
float temperatureC = NAN;
float humidityPct = NAN;

uint8_t pmsFrame[PMS_FRAME_SIZE];
uint8_t pmsFrameIndex = 0;
bool pmsReadingValid = false;
uint16_t pm1Value = 0;
uint16_t pm25Value = 0;
uint16_t pm10Value = 0;
unsigned long lastPmsFrameMillis = 0;

struct MQReading {
  int raw = 0;
  float volts = 0.0f;
  int average = 0;
  int minimum = 0;
  int maximum = 0;
  int span = 0;
  bool valid = false;
};

MQReading mq136Reading;
MQReading mq131Reading;
MQReading mq135Reading;
MQReading mq7Reading;

MQReading readMqReading(uint8_t pin) {
  const uint8_t sampleCount = 12;
  int minimum = 4095;
  int maximum = 0;
  long total = 0;

  for (uint8_t i = 0; i < sampleCount; ++i) {
    const int sample = analogRead(pin);
    if (sample < minimum) minimum = sample;
    if (sample > maximum) maximum = sample;
    total += sample;
    delay(2);
  }

  MQReading reading;
  const int average = (int)((total + sampleCount / 2) / sampleCount);
  const int span = maximum - minimum;
  reading.average = average;
  reading.minimum = minimum;
  reading.maximum = maximum;
  reading.span = span;
  // Rail and unstable samples are treated as disconnected/unreliable. A stable
  // floating input cannot be proven connected by ADC software alone.
  reading.valid = average > 32 && average < 4063 && span <= 40;
  reading.raw = average;
  reading.volts = (average * 3.3f) / 4095.0f;
  return reading;
}

// Exact legacy linear formulae from esp32/esp32.ino. They are approximations,
// not gas-specific calibration curves; no H2S formula exists in that firmware.
float legacyMq135Nh3(float volts) {
  return constrain(volts * 10.0f, 0.0f, 200.0f);
}
float legacyMq135Nox(float volts) {
  return constrain(volts * 15.0f, 0.0f, 300.0f);
}
float legacyMq135Co2(float volts) {
  return constrain(350.0f + volts * 1000.0f, 350.0f, 10000.0f);
}
float legacyMq7Co(int raw) {
  return raw * (3.3f / 4095.0f) * 20.0f;
}
float legacyMq131O3(int raw) {
  return raw * (3.3f / 4095.0f) * 10.0f;
}

void sampleMqSensors() {
  mq136Reading = readMqReading(MQ136_PIN);
  mq131Reading = readMqReading(MQ131_PIN);
  mq135Reading = readMqReading(MQ135_PIN);
  mq7Reading = readMqReading(MQ7_PIN);
}

void sampleDhtSensor() {
  dhtReadingValid = false;
  temperatureC = 0.0f;
  humidityPct = 0.0f;

  const float humidity = dht.readHumidity();
  const float temperature = dht.readTemperature();
  if (!isfinite(humidity) || !isfinite(temperature) ||
      humidity < 0.0f || humidity > 100.0f ||
      temperature < -40.0f || temperature > 80.0f) {
    return;
  }

  humidityPct = humidity;
  temperatureC = temperature;
  dhtReadingValid = true;
}

void processPmsFrame() {
  const uint16_t frameLength = ((uint16_t)pmsFrame[2] << 8) | pmsFrame[3];
  if (frameLength != PMS_FRAME_LENGTH) return;

  uint16_t checksum = 0;
  for (uint8_t i = 0; i < PMS_FRAME_SIZE - 2; ++i) checksum += pmsFrame[i];
  const uint16_t receivedChecksum = ((uint16_t)pmsFrame[30] << 8) | pmsFrame[31];
  if (checksum != receivedChecksum) return;

  // Use atmospheric-environment values (bytes 10–15), in micrograms/m³.
  pm1Value  = ((uint16_t)pmsFrame[10] << 8) | pmsFrame[11];
  pm25Value = ((uint16_t)pmsFrame[12] << 8) | pmsFrame[13];
  pm10Value = ((uint16_t)pmsFrame[14] << 8) | pmsFrame[15];
  pmsReadingValid = true;
  lastPmsFrameMillis = millis();
}

void pollPmsSensor() {
  // Consume only bytes already available; no wait loop or blocking sensor timeout.
  while (pmsSerial.available() > 0) {
    const uint8_t value = (uint8_t)pmsSerial.read();

    if (pmsFrameIndex == 0) {
      if (value == 0x42) pmsFrame[pmsFrameIndex++] = value;
      continue;
    }
    if (pmsFrameIndex == 1) {
      if (value == 0x4D) {
        pmsFrame[pmsFrameIndex++] = value;
      } else {
        pmsFrameIndex = (value == 0x42) ? 1 : 0;
        if (pmsFrameIndex == 1) pmsFrame[0] = value;
      }
      continue;
    }

    pmsFrame[pmsFrameIndex++] = value;
    if (pmsFrameIndex == PMS_FRAME_SIZE) {
      processPmsFrame();
      pmsFrameIndex = 0;
    }
  }
}

void printSensorSummary(unsigned long cycleNumber) {
  const bool pmsValid = pmsReadingValid && millis() - lastPmsFrameMillis <= PMS_STALE_INTERVAL_MS;
  const char* dhtStatus = dhtReadingValid ? "[OK]" : "[MISSING/INVALID: 0]";
  const char* pmsStatus = pmsValid ? "[OK]" : "[MISSING/INVALID: 0]";
  const char* mq131Status = mq131Reading.valid ? "[VALID; legacy uncalibrated estimate]" : "[INVALID; diagnostic estimate transmitted]";
  const char* mq136Status = mq136Reading.valid ? "[VALID ADC]" : "[INVALID ADC]";
  const char* mq135Status = mq135Reading.valid ? "[VALID; legacy uncalibrated estimate]" : "[INVALID; diagnostic value transmitted]";
  const char* mq7Status = mq7Reading.valid ? "[VALID; legacy uncalibrated estimate]" : "[INVALID; diagnostic value transmitted]";

  Serial.printf("[Cycle %lu] DHT T=%.1fC %s RH=%.1f%% %s | PMS PM1=%u PM2.5=%u PM10=%u %s\n",
    cycleNumber, dhtReadingValid ? temperatureC : 0.0f, dhtStatus,
    dhtReadingValid ? humidityPct : 0.0f, dhtStatus,
    pmsValid ? (unsigned)pm1Value : 0U,
    pmsValid ? (unsigned)pm25Value : 0U,
    pmsValid ? (unsigned)pm10Value : 0U, pmsStatus);
  Serial.printf("[Cycle %lu] MQ7 CO=%.1f %s | MQ131 O3=%.1f %s | MQ136 H2S=UNCALIBRATED RAW ADC=%d V=%.3f %s\n",
    cycleNumber, legacyMq7Co(mq7Reading.raw), mq7Status,
    legacyMq131O3(mq131Reading.raw), mq131Status,
    mq136Reading.average, mq136Reading.volts, mq136Status);
  Serial.printf("[Cycle %lu] MQ135 NH3=%.1f NOx=%.1f CO2=%.1f ADC=%d %s\n",
    cycleNumber,
    legacyMq135Nh3(mq135Reading.volts),
    legacyMq135Nox(mq135Reading.volts),
    legacyMq135Co2(mq135Reading.volts),
    mq135Reading.raw, mq135Status);

  const char* mq135RejectReason = mq135Reading.average <= 32 ? "average <= 32" :
    mq135Reading.average >= 4063 ? "average >= 4063" :
    mq135Reading.span > 40 ? "span > 40" : "none";
  const char* mq7RejectReason = mq7Reading.average <= 32 ? "average <= 32" :
    mq7Reading.average >= 4063 ? "average >= 4063" :
    mq7Reading.span > 40 ? "span > 40" : "none";
  Serial.printf("[Cycle %lu] MQ135 ADC avg=%d min=%d max=%d span=%d V=%.3f ",
    cycleNumber, mq135Reading.average, mq135Reading.minimum, mq135Reading.maximum,
    mq135Reading.span, mq135Reading.average * (3.3f / 4095.0f));
  if (mq135Reading.valid) Serial.println("status=VALID");
  else Serial.printf("status=INVALID reason=%s\n", mq135RejectReason);
  Serial.printf("[Cycle %lu] MQ7 ADC avg=%d min=%d max=%d span=%d V=%.3f ",
    cycleNumber, mq7Reading.average, mq7Reading.minimum, mq7Reading.maximum,
    mq7Reading.span, mq7Reading.average * (3.3f / 4095.0f));
  if (mq7Reading.valid) Serial.println("status=VALID");
  else Serial.printf("status=INVALID reason=%s\n", mq7RejectReason);
}

bool sendTelemetryHTTPS() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[HTTPS] Skipped: Wi-Fi is disconnected.");
    return false;
  }

  if (!networkTimeReady()) {
    Serial.println("[HTTPS] Skipped: waiting for NTP time.");
    return false;
  }

  const bool pmsValid = pmsReadingValid && millis() - lastPmsFrameMillis <= PMS_STALE_INTERVAL_MS;
  const float temperatureValue = dhtReadingValid ? temperatureC : 0.0f;
  const float humidityValue = dhtReadingValid ? humidityPct : 0.0f;
  const float coValue = legacyMq7Co(mq7Reading.raw);
  const float o3Value = legacyMq131O3(mq131Reading.raw);
  const float nh3Value = legacyMq135Nh3(mq135Reading.volts);
  const float noxValue = legacyMq135Nox(mq135Reading.volts);
  const float co2Value = legacyMq135Co2(mq135Reading.volts);
  const int mq135AdcValue = mq135Reading.raw;
  const int h2sRawAdcValue = mq136Reading.average;
  const unsigned pm1Telemetry = pmsValid ? (unsigned)pm1Value : 0U;
  const unsigned pm25Telemetry = pmsValid ? (unsigned)pm25Value : 0U;
  const unsigned pm10Telemetry = pmsValid ? (unsigned)pm10Value : 0U;

  char payload[480];
  const int payloadLength = snprintf(payload, sizeof(payload),
    "{\"temperatura\":%.1f,\"humedad\":%.1f,\"co\":%.1f,\"o3\":%.1f,"
    "\"mq135_adc\":%d,\"h2s\":%d,"
    "\"nh3\":%.1f,\"nox\":%.1f,\"co2\":%.1f,"
    "\"pm1\":%u,\"pm25\":%u,\"pm10\":%u}",
    temperatureValue, humidityValue, coValue, o3Value, mq135AdcValue, h2sRawAdcValue,
    nh3Value, noxValue, co2Value, pm1Telemetry, pm25Telemetry, pm10Telemetry);
  if (payloadLength < 0 || (size_t)payloadLength >= sizeof(payload)) {
    Serial.println("[HTTP] Payload formatting failed; request skipped.");
    return false;
  }

  WiFiClientSecure client;
  client.setCACert(ROOT_CA_CERT);  // Keep strict certificate validation enabled.

  HTTPClient http;
  char url[160];
  snprintf(url, sizeof(url), "https://%s:%u/api/dots/%s", API_HOST, API_PORT, DEVICE_TOKEN);

  Serial.println("[TLS] Connecting with ISRG Root X1 validation enabled.");
  Serial.println("[HTTP] POST /api/dots/[device token hidden]");
  if (!http.begin(client, url)) {
    Serial.println("[HTTP] Could not initialize HTTPS session.");
    return false;
  }

  http.setTimeout(15000);
  http.addHeader("Content-Type", "application/json");
  const int httpCode = http.POST((uint8_t*)payload, (size_t)payloadLength);
  Serial.printf("[HTTP] Status: %d\n", httpCode);
  if (httpCode > 0) {
    Serial.print("[HTTP] Server response: ");
    Serial.println(http.getString());
  } else {
    Serial.print("[HTTP] Transport/TLS error: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();
  return httpCode >= 200 && httpCode < 300;
}

bool ntpStartIssued = false;
bool ntpStatusReported = false;
bool wifiAttemptActive = false;
bool wifiWasConnected = false;
unsigned long wifiAttemptStartedMillis = 0;
unsigned long previousWifiRetryMillis = 0;

void startWiFiAttempt() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  wifiAttemptStartedMillis = millis();
  previousWifiRetryMillis = wifiAttemptStartedMillis;
  wifiAttemptActive = true;
  Serial.println("[WiFi] Connecting...");
}

void startNtpSynchronization() {
  Serial.println("[NTP] Starting UTC synchronization...");
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.nist.gov");
  ntpStartIssued = true;
  ntpStatusReported = false;
}

bool networkTimeReady() {
  if (!ntpStartIssued) return false;
  const time_t currentTime = time(nullptr);
  if (currentTime < 1700000000) return false;

  if (!ntpStatusReported) {
    struct tm timeInfo;
    if (gmtime_r(&currentTime, &timeInfo)) {
      char formatted[32];
      strftime(formatted, sizeof(formatted), "%Y-%m-%d %H:%M:%S UTC", &timeInfo);
      Serial.printf("[NTP] Time synchronized: %s\n", formatted);
    } else {
      Serial.println("[NTP] System clock is valid.");
    }
    ntpStatusReported = true;
  }
  return true;
}

void maintainWiFiConnection() {
  const unsigned long now = millis();
  if (WiFi.status() == WL_CONNECTED) {
    wifiAttemptActive = false;
    if (!wifiWasConnected) {
      wifiWasConnected = true;
      Serial.print("[WiFi] Connected; local IP: ");
      Serial.println(WiFi.localIP());
      Serial.printf("[WiFi] RSSI: %d dBm\n", WiFi.RSSI());
      startNtpSynchronization();
    }
    return;
  }

  if (wifiWasConnected) {
    wifiWasConnected = false;
    ntpStartIssued = false;
    Serial.println("[WiFi] Connection lost; retrying.");
  }

  if (wifiAttemptActive && now - wifiAttemptStartedMillis >= 20000) {
    Serial.printf("[WiFi] Connection attempt timed out (status %d).\n", WiFi.status());
    WiFi.disconnect(false);
    wifiAttemptActive = false;
    previousWifiRetryMillis = now;
  }

  if (!wifiAttemptActive && now - previousWifiRetryMillis >= 5000) {
    startWiFiAttempt();
  }
}




void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
  Serial.begin(115200);
  Serial.println();
  Serial.println("========================================");
  Serial.println(FIRMWARE_VERSION);
  Serial.println("========================================");

  Serial.println("[Sensors] Initializing all MQ inputs, DHT and PMS5003.");
  Serial.printf("[Pins] MQ136=%u MQ131=%u MQ135=%u MQ7=%u DHT=%u PMS RX=%d TX=%d\n",
                MQ136_PIN, MQ131_PIN, MQ135_PIN, MQ7_PIN, DHT_PIN, PMS_RX_PIN, PMS_TX_PIN);

  analogReadResolution(12);
  analogSetPinAttenuation(MQ136_PIN, ADC_11db);
  analogSetPinAttenuation(MQ131_PIN, ADC_11db);
  analogSetPinAttenuation(MQ135_PIN, ADC_11db);
  analogSetPinAttenuation(MQ7_PIN, ADC_11db);
  dht.begin();
  pmsSerial.begin(9600, SERIAL_8N1, PMS_RX_PIN, PMS_TX_PIN);

  sampleMqSensors();
  sampleDhtSensor();
  startWiFiAttempt();
}

void loop() {
  const unsigned long now = millis();

  pollPmsSensor();
  maintainWiFiConnection();

  if (now - previousTelemetryMillis >= TELEMETRY_INTERVAL_MS) {
    previousTelemetryMillis = now;
    ++telemetryCycleNumber;
    sampleMqSensors();
    sampleDhtSensor();
    printSensorSummary(telemetryCycleNumber);
    sendTelemetryHTTPS();
  }
}
