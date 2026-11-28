#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <DHT.h>

// ============================================================
// CONFIGURACIÓN DE RED Y PLATAFORMA
// ============================================================

#define FIRMWARE_VERSION "AirSunBox ESP32 v2.0 (TLS-Strict)"

// --- Credenciales Wi-Fi ---
// Configure aquí el SSID y la contraseña de la red Wi-Fi de 2.4 GHz
const char* WIFI_SSID = "TU_WIFI_SSID";
const char* WIFI_PASS = "TU_WIFI_PASSWORD";

// --- Endpoint de la Plataforma AirSunBox ---
// Ruta de ingesta: POST /api/dots/<DEVICE_TOKEN>
// NOTA IMPORTANTE DE RED:
// La IP pública de la instancia EC2 (anteriormente 18.223.121.208) cambia si la
// instancia se apaga o reinicia sin Elastic IP (ver Runbook sección I-11).
// Verifique la IP o dominio activo antes del flasheo.
const char* API_HOST = "18.223.121.208";
const uint16_t API_PORT = 443;
const char* DEVICE_TOKEN = "459a0a3d912fe05514c7e235dc67b0dd9e7e3417e762242d";

// Certificado Raíz CA de Let's Encrypt (ISRG Root X1)
// Empleado para validar la cadena TLS en lugar de setInsecure().
// Si se utiliza un certificado autofirmado para la IP directa, reemplace este CA
// por el certificado público del servidor correspondiente.
const char* ROOT_CA_CERT = \
"-----BEGIN CERTIFICATE-----\n" \
"MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw\n" \
"TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh\n" \
"cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4\n" \
"WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu\n" \
"ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY\n" \
"MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc\n" \
"h77ct984kIxuPOZXoHj3dcKi/vVqbvY0174gC0vc7g37WD4ETo5dd+ZZ2NP8ET2e\n" \
"P5SpXCwcK7dVElbVMT6cxVeNTTV+CHcjQwg8gtnOjOPW4GV5Q7hDzxc5942TLDCy\n" \
"RqCaCjWNdXAgo9L8FcdgpuZ223YDnR70PQFLCLKTDVVMrntpkCAEBivl5P99wgVX\n" \
"zq/kWZwkG311QtAXOtWNTZflElOE3635yHxYhpCNOWBfZRPx9w7bZoPpmEZlUqrU\n" \
"vOj4EUywP63HSld71cceE23EPGO14SuMNXH00NOgIBU24WNB3TaczP23N1flU991\n" \
"aHYewtuFuxPQBEUE25YY2h83SexxzvxY88HbPEsYlqbleElKegVDW97zDTbhKILu\n" \
"36unKc0YTbx57+ODUZ78Y5i8CTFVeqWM9IBgvnHSLeBDvdqgewQAPqDzM/+pu6D2\n" \
"t3JnZ36zTV5nx+giOPoy+UM65mVVNIKVFY3CeGQV7pE2DYZrG23cLqursPrHxUhv\n" \
"oc4+WkDpIN199ehysQgCTdgWh00J/WuOk/ORQgLIIT8Rwa0PKMVFk280Wu90Z9gc\n" \
"Z5vm450NAbvdDBVtddNbFi9gSdnZTHd50N8UOp3hpdcwdJfTyV9U8n5FTYnNz8KY\n" \
"19hudkh/vN545HxFArTx5MI8UyAcMlg0LTdvqt7mAQIDBg==\n" \
"-----END CERTIFICATE-----\n";

// ============================================================
// ASIGNACIÓN DE HARDWARE (PINOUT REQUERIDO)
// ============================================================

#define PIN_MQ136    34   // Sensor SO2
#define PIN_MQ131    35   // Sensor O3
#define PIN_MQ135    32   // Sensor NH3, NOx, CO2, H2S
#define PIN_MQ7      33   // Sensor CO
#define PIN_DHT      25   // Sensor DHT11 de Temperatura / Humedad
#define DHT_TYPE     DHT11

#define PMS_RX_PIN   13   // Conectar a TX del PMS5003
#define PMS_TX_PIN   14   // Conectar a RX del PMS5003

// ============================================================
// TEMPORIZACIÓN DE MUESTREO (TESTING)
// ============================================================

#define TELEMETRY_INTERVAL_MS   10000   // Transmisión frecuente cada 10 segundos
#define DHT_READ_INTERVAL_MS     3000   // Lectura del DHT11 cada 3 segundos

// ============================================================
// INSTANCIAS Y OBJETOS
// ============================================================

DHT dht(PIN_DHT, DHT_TYPE);
HardwareSerial pmsSerial(2);

// ============================================================
// ESTRUCTURAS Y VARIABLES GLOBALES
// ============================================================

unsigned long lastTelemetryMillis = 0;
unsigned long lastDhtMillis = 0;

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
float ppm_co  = 0.0;
float ppm_o3  = 0.0;

struct PMSData {
  uint16_t pm1_0 = 0;
  uint16_t pm2_5 = 0;
  uint16_t pm10_0 = 0;
  bool valid = false;
};

PMSData pmsData;

// ============================================================
// GESTIÓN WI-FI CON RECONEXIÓN AUTOMÁTICA
// ============================================================

void ensureWiFiConnection() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.println("\n[WiFi] Desconectado. Intentando establecer conexion...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  unsigned long startAttemptTime = millis();
  const unsigned long wifiTimeout = 15000; // 15 segundos timeout por intento

  while (WiFi.status() != WL_CONNECTED && (millis() - startAttemptTime < wifiTimeout)) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[WiFi] Conectado exitosamente.");
    Serial.print("[WiFi] IP local asignada: ");
    Serial.println(WiFi.localIP());
    Serial.print("[WiFi] RSSI (intensidad de señal): ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
  } else {
    Serial.println("\n[WiFi] Fallo al conectar. Reintentando en el proximo ciclo.");
  }
}

// ============================================================
// LECTURA DE SENSORES
// ============================================================

bool readDHTSensor() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (isnan(h) || isnan(t)) {
    Serial.println("[Sensors] Error: Fallo en la lectura del sensor DHT11.");
    return false;
  }

  humedad = h;
  temperatura = t;
  return true;
}

void readGasSensors() {
  adc_mq7   = analogRead(PIN_MQ7);
  adc_mq135 = analogRead(PIN_MQ135);
  adc_mq131 = analogRead(PIN_MQ131);
  adc_mq136 = analogRead(PIN_MQ136);

  // Conversión MQ-135: NH3, NOx, CO2
  float v135 = adc_mq135 * (3.3f / 4095.0f);
  ppm_nh3 = constrain(v135 * 10.0f, 0.0f, 200.0f);
  ppm_nox = constrain(v135 * 15.0f, 0.0f, 300.0f);
  ppm_co2 = constrain(350.0f + (v135 * 1000.0f), 350.0f, 10000.0f);

  // Conversión MQ-136: SO2
  float v136 = adc_mq136 * (3.3f / 4095.0f);
  ppm_so2 = constrain(v136 * 40.0f, 0.0f, 200.0f);

  // Conversión MQ-7: CO
  ppm_co = adc_mq7 * (3.3f / 4095.0f) * 20.0f;

  // Conversión MQ-131: O3
  ppm_o3 = adc_mq131 * (3.3f / 4095.0f) * 10.0f;
}

bool readPMSSensor() {
  const unsigned long timeout = 3000;
  unsigned long startTime = millis();
  uint8_t rx_buffer[32];
  int index = 0;

  while (millis() - startTime < timeout) {
    while (pmsSerial.available()) {
      uint8_t c = pmsSerial.read();

      if (index == 0 && c != 0x42) continue;
      if (index == 1 && c != 0x4D) {
        index = 0;
        continue;
      }

      if (index < 32) {
        rx_buffer[index++] = c;
      }

      if (index == 32) {
        uint16_t checksum = 0;
        for (int i = 0; i < 30; i++) {
          checksum += rx_buffer[i];
        }

        uint16_t receivedChecksum = (rx_buffer[30] << 8) | rx_buffer[31];
        if (checksum == receivedChecksum) {
          pmsData.pm1_0  = (rx_buffer[4] << 8) | rx_buffer[5];
          pmsData.pm2_5  = (rx_buffer[6] << 8) | rx_buffer[7];
          pmsData.pm10_0 = (rx_buffer[8] << 8) | rx_buffer[9];
          pmsData.valid  = true;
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
// TRANSMISIÓN HTTPS CON VALIDACIÓN DE CERTIFICADO
// ============================================================

bool sendTelemetryHTTPS() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[HTTPS] Cancelado: Sin conexion Wi-Fi.");
    return false;
  }

  WiFiClientSecure client;
  // Carga explícita del CA raíz de producción (sin setInsecure())
  client.setCACert(ROOT_CA_CERT);

  HTTPClient http;
  char fullUrl[256];
  snprintf(fullUrl, sizeof(fullUrl), "https://%s:%u/api/dots/%s", API_HOST, API_PORT, DEVICE_TOKEN);

  Serial.print("\n[HTTPS] Conectando a: ");
  Serial.println(fullUrl);

  if (!http.begin(client, fullUrl)) {
    Serial.println("[HTTPS] Error: No fue posible inicializar la sesion HTTPClient.");
    return false;
  }

  http.setTimeout(12000);
  http.addHeader("Content-Type", "application/json");

  // El backend normaliza variables a minúsculas y valida contra el catálogo del dispositivo.
  // Mantenemos compatibilidad total con el contrato existente del backend:
  char payload[512];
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

  Serial.println("[HTTPS] Payload generado:");
  Serial.println(payload);

  int httpCode = http.POST(payload);

  Serial.print("[HTTPS] Codigo de respuesta HTTP: ");
  Serial.println(httpCode);

  if (httpCode > 0) {
    String response = http.getString();
    Serial.print("[HTTPS] Cuerpo de la respuesta: ");
    Serial.println(response);
  } else {
    Serial.print("[HTTPS] Error en envio. Codigo interno de fallo: ");
    Serial.println(http.errorToString(httpCode).c_str());
  }

  http.end();
  return (httpCode >= 200 && httpCode < 300);
}

// ============================================================
// SETUP
// ============================================================

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("==================================================");
  Serial.println(FIRMWARE_VERSION);
  Serial.println("==================================================");
  Serial.println("[Init] Mapeo de pines de sensores:");
  Serial.printf("  - MQ-136 SO2:  GPIO %d\n", PIN_MQ136);
  Serial.printf("  - MQ-131 O3:   GPIO %d\n", PIN_MQ131);
  Serial.printf("  - MQ-135 Multi:GPIO %d\n", PIN_MQ135);
  Serial.printf("  - MQ-7   CO:   GPIO %d\n", PIN_MQ7);
  Serial.printf("  - DHT11 Temp:  GPIO %d\n", PIN_DHT);
  Serial.printf("  - PMS5003 RX:  GPIO %d | TX: GPIO %d\n", PMS_RX_PIN, PMS_TX_PIN);
  Serial.println("==================================================");

  analogReadResolution(12);

  dht.begin();
  pmsSerial.begin(9600, SERIAL_8N1, PMS_RX_PIN, PMS_TX_PIN);

  ensureWiFiConnection();
  readDHTSensor();
}

// ============================================================
// LOOP PRINCIPAL (MODO TESTING FRECUENTE: CADA 10 SEGUNDOS)
// ============================================================

void loop() {
  unsigned long currentMillis = millis();

  // Verificación y reconexión activa de Wi-Fi
  if (WiFi.status() != WL_CONNECTED) {
    ensureWiFiConnection();
  }

  // Lectura periódica de DHT11
  if (currentMillis - lastDhtMillis >= DHT_READ_INTERVAL_MS) {
    lastDhtMillis = currentMillis;
    readDHTSensor();
  }

  // Ciclo principal de lectura y transmisión de telemetría (10s)
  if (currentMillis - lastTelemetryMillis >= TELEMETRY_INTERVAL_MS) {
    lastTelemetryMillis = currentMillis;

    Serial.println("\n----------------- [NUEVO CICLO DE MEDICION] -----------------");
    readGasSensors();
    bool pmsSuccess = readPMSSensor();
    if (!pmsSuccess) {
      Serial.println("[Sensors] PMS5003: Sin trama valida (se reporta 0)");
    }

    sendTelemetryHTTPS();
  }
}
