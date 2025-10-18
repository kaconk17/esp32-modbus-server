#include <WiFi.h>
#include <ModbusTCP.h>
#include <PZEM004Tv30.h>

// ====== Wi-Fi credentials ======
const char* ssid     = "wifi_ssid";
const char* password = "wifi_password";

// ====== LED indicator ======
#define WIFI_LED 2  // built-in LED on most ESP32 boards

// ====== PZEM pins ======
#define RXD2 16
#define TXD2 17
PZEM004Tv30 pzem(Serial2, RXD2, TXD2);

// ====== Modbus TCP server ======
ModbusTCP mb;

// ====== Wi-Fi reconnect logic ======
unsigned long lastWifiCheck = 0;
unsigned long lastBlink = 0;
bool ledState = false;

// Function to keep LED state based on WiFi connection
void updateWiFiLED() {
  if (WiFi.status() == WL_CONNECTED) {
    digitalWrite(WIFI_LED, HIGH); // LED ON when connected
  } else {
    // Blink LED every 500 ms when disconnected
    if (millis() - lastBlink > 500) {
      lastBlink = millis();
      ledState = !ledState;
      digitalWrite(WIFI_LED, ledState);
    }
  }
}

// Function to handle reconnect
void ensureWiFiConnected() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("⚠️  WiFi lost! Reconnecting...");
    WiFi.disconnect();
    WiFi.begin(ssid, password);
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
      delay(500);
      Serial.print(".");
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\n✅ WiFi reconnected!");
      Serial.print("IP address: ");
      Serial.println(WiFi.localIP());
    } else {
      Serial.println("\n❌ WiFi reconnect failed");
    }
  }
}

// Helper: write float into 2 Modbus holding registers
void writeFloatHreg(ModbusTCP& mb, uint16_t addr, float value) {
  uint16_t* ptr = reinterpret_cast<uint16_t*>(&value);
  mb.Hreg(addr,   ptr[1]);
  mb.Hreg(addr+1, ptr[0]);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=== ESP32 ModbusTCP Server + PZEM004T + WiFi LED ===");

  pinMode(WIFI_LED, OUTPUT);
  digitalWrite(WIFI_LED, LOW);

  // Connect WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    updateWiFiLED();  // Blink while waiting
  }
  Serial.println();
  Serial.print("Connected! IP: ");
  Serial.println(WiFi.localIP());
  digitalWrite(WIFI_LED, HIGH); // LED ON when connected

  // Start Modbus TCP Server
  mb.server();
  mb.addHreg(0, 0, 12);
}

void loop() {
  mb.task();  // handle Modbus TCP requests

  // Wi-Fi check every 5 seconds
  if (millis() - lastWifiCheck > 5000) {
    ensureWiFiConnected();
    lastWifiCheck = millis();
  }

  updateWiFiLED();  // Keep LED updated

  // Read PZEM data every 1 second
  static unsigned long lastRead = 0;
  if (millis() - lastRead > 1000) {
    lastRead = millis();

    float v = pzem.voltage();
    float i = pzem.current();
    float p = pzem.power();
    float e = pzem.energy();
    float f = pzem.frequency();
    float pf = pzem.pf();

    Serial.printf("V=%.1fV I=%.2fA P=%.1fW E=%.2fkWh F=%.1fHz PF=%.2f\n",
                  v, i, p, e, f, pf);

    writeFloatHreg(mb, 0, v);
    writeFloatHreg(mb, 2, i);
    writeFloatHreg(mb, 4, p);
    writeFloatHreg(mb, 6, e);
    writeFloatHreg(mb, 8, f);
    writeFloatHreg(mb,10, pf);
  }
}
