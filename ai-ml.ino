#include <WiFi.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "mbedtls/sha256.h"
#include "mbedtls/aes.h"

// --- KONFIGURASI WiFi (tetap wifi-mamat) ---
const char* ssid = "wifi-mamat";
const char* password = "naginata124568910";

// Flask di PC: ganti IP dengan IPv4 PC di jaringan wifi-mamat (ipconfig)
const char* serverName = "http://192.168.43.130:5000/data";
const char* apiKey = "keyesp32";

const char* web_user = "admin";
const char* web_pass = "iotsecure123";

const unsigned long WIFI_CONNECT_TIMEOUT_MS = 30000;
const unsigned long WIFI_RETRY_INTERVAL_MS  = 15000;
const unsigned long HEAP_LOG_INTERVAL_MS    = 30000;
const unsigned long SENSOR_INTERVAL_MS      = 5000;
const uint16_t HTTP_TIMEOUT_MS              = 5000;

unsigned long lastWifiRetryMs = 0;
unsigned long lastHeapLogMs   = 0;

WebServer webServer(80);

const int pinSensorSuhu = 4;
const int pinSensorPH   = 34;
const int pinSensorTDS  = 35;

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
OneWire oneWire(pinSensorSuhu);
DallasTemperature sensorSuhu(&oneWire);

float voltPH4 = 3.100;
float voltPH9 = 2.730;
unsigned long lastSend = 0;
float lastSuhuC = 0.0;
float lastPH = 0.0;
float lastTDS = 0.0;

uint8_t aesKey[16] = {
  0x31, 0x32, 0x33, 0x34, 0x41, 0x42, 0x43, 0x44,
  0x35, 0x36, 0x37, 0x38, 0x45, 0x46, 0x47, 0x48
};
uint8_t aesIv[16] = {
  0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
  0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x12, 0x34
};

String toHex(const uint8_t* data, size_t len) {
  const char* hex = "0123456789abcdef";
  String out;
  out.reserve(len * 2);
  for (size_t i = 0; i < len; i++) {
    out += hex[(data[i] >> 4) & 0x0F];
    out += hex[data[i] & 0x0F];
  }
  return out;
}

String sha256Hex(const String& input) {
  uint8_t hash[32];
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts_ret(&ctx, 0);
  mbedtls_sha256_update_ret(&ctx, (const uint8_t*)input.c_str(), input.length());
  mbedtls_sha256_finish_ret(&ctx, hash);
  mbedtls_sha256_free(&ctx);
  return toHex(hash, sizeof(hash));
}

String aesEncryptCbcHex(const String& plaintext) {
  size_t inputLen = plaintext.length();
  size_t paddedLen = ((inputLen / 16) + 1) * 16;
  uint8_t* inputBuf = new uint8_t[paddedLen];
  uint8_t* outputBuf = new uint8_t[paddedLen];
  if (!inputBuf || !outputBuf) {
    delete[] inputBuf;
    delete[] outputBuf;
    return "";
  }

  memcpy(inputBuf, plaintext.c_str(), inputLen);
  uint8_t padVal = paddedLen - inputLen;
  for (size_t i = inputLen; i < paddedLen; i++) {
    inputBuf[i] = padVal;
  }

  uint8_t ivLocal[16];
  memcpy(ivLocal, aesIv, sizeof(aesIv));

  mbedtls_aes_context aes;
  mbedtls_aes_init(&aes);
  int result = mbedtls_aes_setkey_enc(&aes, aesKey, 128);
  if (result == 0) {
    result = mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_ENCRYPT, paddedLen, ivLocal, inputBuf, outputBuf);
  }
  mbedtls_aes_free(&aes);

  String encryptedHex = "";
  if (result == 0) {
    encryptedHex = toHex(outputBuf, paddedLen);
  }

  delete[] inputBuf;
  delete[] outputBuf;
  return encryptedHex;
}

String buildPlainPayload(float suhuC, float nPH, float nTDS) {
  return "{\"suhu\":" + String(suhuC, 1) +
         ",\"ph\":" + String(nPH, 2) +
         ",\"tds\":" + String(nTDS, 0) + "}";
}

bool checkWebAuth() {
  if (webServer.authenticate(web_user, web_pass)) {
    return true;
  }
  webServer.requestAuthentication();
  return false;
}

void handleRoot() {
  if (!checkWebAuth()) return;

  String plainPayload = buildPlainPayload(lastSuhuC, lastPH, lastTDS);
  String sig = sha256Hex(plainPayload);
  String enc = aesEncryptCbcHex(plainPayload);

  String html = "<!DOCTYPE html><html><head><meta charset='utf-8'><title>ESP32 Secure Monitor</title></head><body>";
  html += "<h2>ESP32 IoT Secure Monitor</h2>";
  html += "<p><b>Suhu:</b> " + String(lastSuhuC, 1) + " C</p>";
  html += "<p><b>pH:</b> " + String(lastPH, 2) + "</p>";
  html += "<p><b>TDS:</b> " + String(lastTDS, 0) + " ppm</p>";
  html += "<p><b>SHA256:</b><br>" + sig + "</p>";
  html += "<p><b>AES-CBC (hex):</b><br>" + enc + "</p>";
  html += "</body></html>";
  webServer.send(200, "text/html", html);
}

void handleTelemetryJson() {
  if (!checkWebAuth()) return;

  String plainPayload = buildPlainPayload(lastSuhuC, lastPH, lastTDS);
  String sig = sha256Hex(plainPayload);
  String enc = aesEncryptCbcHex(plainPayload);

  String securePayload = "{\"data\":" + plainPayload +
                         ",\"sha256\":\"" + sig +
                         "\",\"aes_cbc_hex\":\"" + enc + "\"}";
  webServer.send(200, "application/json", securePayload);
}

void setupWebServer() {
  webServer.on("/", HTTP_GET, handleRoot);
  webServer.on("/telemetry", HTTP_GET, handleTelemetryJson);
  webServer.begin();
  Serial.println("Web server berjalan di port 80");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Buka browser  : http://");
    Serial.println(WiFi.localIP());
  }
}

const char* wifiStatusText(wl_status_t status) {
  switch (status) {
    case WL_IDLE_STATUS:     return "IDLE";
    case WL_NO_SSID_AVAIL:   return "SSID tidak ditemukan";
    case WL_SCAN_COMPLETED:  return "SCAN selesai";
    case WL_CONNECTED:       return "TERHUBUNG";
    case WL_CONNECT_FAILED:  return "CONNECT gagal (cek password)";
    case WL_CONNECTION_LOST: return "Koneksi putus";
    case WL_DISCONNECTED:    return "DISCONNECTED";
    default:                 return "status lain";
  }
}

void logFreeHeap(const char* label) {
  Serial.print(label);
  Serial.print("Free Heap: ");
  Serial.println(ESP.getFreeHeap());
}

void checkWifiSecurity() {
  int n = WiFi.scanNetworks(false, true);
  wifi_auth_mode_t mode = WIFI_AUTH_OPEN;
  String connected = WiFi.SSID();

  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i) == connected) {
      mode = WiFi.encryptionType(i);
      break;
    }
  }

  if (mode == WIFI_AUTH_WPA2_PSK || mode == WIFI_AUTH_WPA3_PSK ||
      mode == WIFI_AUTH_WPA2_WPA3_PSK) {
    Serial.println("WiFi: enkripsi aman (WPA2/WPA3).");
  } else {
    Serial.print("WiFi: peringatan, mode=");
    Serial.println((int)mode);
  }
}

void printWifiInfo() {
  Serial.println("WiFi Terhubung!");
  Serial.print("IP ESP32      : ");
  Serial.println(WiFi.localIP());
  Serial.print("Gateway       : ");
  Serial.println(WiFi.gatewayIP());
  Serial.print("RSSI (dBm)    : ");
  Serial.println(WiFi.RSSI());
  Serial.print("Flask POST    : ");
  Serial.println(serverName);
}

bool connectWifiBlocking(bool updateDisplay) {
  if (updateDisplay) {
    display.clearDisplay();
    display.setCursor(0, 10);
    display.println("CONNECTING WIFI...");
    display.display();
  }

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  WiFi.disconnect(true);
  delay(100);
  WiFi.begin(ssid, password);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    printWifiInfo();
    checkWifiSecurity();
    return true;
  }

  Serial.print("WiFi Gagal/Timeout! (");
  Serial.print(wifiStatusText(WiFi.status()));
  Serial.println(") — akan dicoba lagi di loop.");
  return false;
}

void ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }
  if (millis() - lastWifiRetryMs < WIFI_RETRY_INTERVAL_MS) {
    return;
  }
  lastWifiRetryMs = millis();

  Serial.println("WiFi putus — reconnect...");
  WiFi.disconnect(true);
  delay(100);
  WiFi.begin(ssid, password);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < 10000) {
    delay(300);
  }

  if (WiFi.status() == WL_CONNECTED) {
    printWifiInfo();
    checkWifiSecurity();
  } else {
    Serial.print("WiFi retry gagal: ");
    Serial.println(wifiStatusText(WiFi.status()));
  }
}

void sendToFlask(float suhuC, float nPH, float nTDS) {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  String plainPayload = buildPlainPayload(suhuC, nPH, nTDS);
  String sig = sha256Hex(plainPayload);
  String enc = aesEncryptCbcHex(plainPayload);
  String payload = "{\"suhu\":" + String(suhuC, 1) +
                   ",\"ph\":" + String(nPH, 2) +
                   ",\"tds\":" + String(nTDS, 0) +
                   ",\"sha256\":\"" + sig +
                   "\",\"aes_cbc_hex\":\"" + enc + "\"}";

  HTTPClient http;
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.begin(serverName);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-API-Key", apiKey);

  int httpCode = http.POST(payload);
  if (httpCode > 0) {
    Serial.printf("Server Response Code: %d\n", httpCode);
    String response = http.getString();
    if (response.length() > 0) {
      Serial.println("Response: " + response);
    }
  } else {
    Serial.printf("Gagal kirim ke server! Error: %s\n", http.errorToString(httpCode).c_str());
  }
  http.end();
}

void readSensors(float& suhuC, float& nPH, float& nTDS) {
  sensorSuhu.requestTemperatures();
  suhuC = sensorSuhu.getTempCByIndex(0);

  int rawTDS = analogRead(pinSensorTDS);
  float vTDS = (rawTDS * 3.3) / 4095.0;
  nTDS = (133.42 * pow(vTDS, 3) - 255.86 * pow(vTDS, 2) + 857.39 * vTDS) * 0.5;

  long pH_sum = 0;
  for (int i = 0; i < 10; i++) {
    pH_sum += analogRead(pinSensorPH);
    delay(5);
  }
  float vPH = ((pH_sum / 10.0) * 3.3) / 4095.0;
  nPH = ((9.01 - 4.01) / (voltPH9 - voltPH4)) * (vPH - voltPH4) + 4.01;
}

void updateDisplay(float suhuC, float nPH, float nTDS) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("--- MONITOR S2 ---");
  display.setCursor(0, 20);
  display.printf("Suhu : %.1f C", suhuC);
  display.setCursor(0, 35);
  display.printf("pH   : %.2f", nPH);
  display.setCursor(0, 50);
  display.printf("TDS  : %.0f ppm", nTDS);
  display.display();
}

void setup() {
  Serial.begin(115200);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for (;;) {}
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 25);
  display.println("SYSTEM STARTING...");
  display.display();

  connectWifiBlocking(true);
  logFreeHeap("Setup ");

  sensorSuhu.begin();
  setupWebServer();
  delay(500);
}

void loop() {
  ensureWifi();

  if (WiFi.status() == WL_CONNECTED) {
    webServer.handleClient();
  }

  unsigned long now = millis();
  if (now - lastHeapLogMs >= HEAP_LOG_INTERVAL_MS) {
    lastHeapLogMs = now;
    logFreeHeap("Loop  ");
  }

  if (now - lastSend < SENSOR_INTERVAL_MS) {
    return;
  }
  lastSend = now;

  float suhuC, nPH, nTDS;
  readSensors(suhuC, nPH, nTDS);
  lastSuhuC = suhuC;
  lastPH = nPH;
  lastTDS = nTDS;

  updateDisplay(suhuC, nPH, nTDS);
  Serial.printf("Suhu: %.1f C | pH: %.2f | TDS: %.0f ppm\n", suhuC, nPH, nTDS);
  sendToFlask(suhuC, nPH, nTDS);
}
