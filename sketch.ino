#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include "time.h"

// ================= USER CONFIG =================
const char* WIFI_SSID   = "Wokwi-GUEST";
const char* WIFI_PASS   = "";

const char* TG_TOKEN    = "9077477894:AAHR9W2n29RgUf9UuWR8-dI6A5mr-Mkyeo4";
const char* TG_CHAT_ID  = "9237146089";

const char* DEVICE_ID   = "0110";
const char* MQTT_BROKER = "broker.emqx.io";
const int   MQTT_PORT   = 1883;

// ================= CYD BUILT-IN TFT PINS =================
#define TFT_CS   15
#define TFT_DC   2
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_MISO 12
#define TFT_BL   21

// ================= EXTERNAL PINS =================
#define BTN_DOSE_PIN   27  // Green Button -> GND
#define BTN_RESET_PIN  35  // Red Button   -> GND (needs 10k pull-up to 3.3V)
#define BUZZER_PIN     22  // Buzzer +     (- to GND)

SPIClass tftSPI(HSPI);
Adafruit_ILI9341 tft = Adafruit_ILI9341(&tftSPI, TFT_DC, TFT_CS, -1);

WiFiClient espClient;
PubSubClient mqtt(espClient);

// ================= MODERN COLOR PALETTE =================
#define COL_WHITE   0xFFFF
#define COL_BLACK   0x0841  // Deep charcoal black
#define COL_GRAY    0x7BEF  // Muted slate
#define COL_BORDER  0xDEFB  // Soft light gray
#define COL_GREEN   0x04A9  // Emerald green
#define COL_RED     0xD8A4  // Alert red

// ================= STATE =================
String medName = "Amlodipine 5mg";
int dailyLimit = 1;
int dosesTaken = 0;
int lastDay = -1;
bool alarmActive = false;
String cachedTime = "08:00 AM";

String statusTopic;
String cmdTopic;

// Non-blocking timers & button debounce
unsigned long lastMqttTry = 0;
unsigned long lastTimeCheck = 0;
unsigned long lastDosePress = 0;
unsigned long lastResetPress = 0;
bool lastDoseState = HIGH;
bool lastResetState = HIGH;

// ================= HELPERS =================
void refreshTimeCache() {
  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 50)) {
    char buf[16];
    strftime(buf, sizeof(buf), "%I:%M %p", &timeinfo);
    String newTime = String(buf);
    if (newTime != cachedTime) {
      cachedTime = newTime;
      updateDisplay();
    }
    if (lastDay != -1 && timeinfo.tm_mday != lastDay) {
      dosesTaken = 0;
      alarmActive = false;
      updateDisplay();
      publishEvent("reset");
    }
    lastDay = timeinfo.tm_mday;
  }
}

String urlEncode(String str) {
  String encoded = "";
  for (int i = 0; i < str.length(); i++) {
    char c = str.charAt(i);
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      encoded += c;
    } else if (c == ' ') {
      encoded += "%20";
    } else {
      char buf[4];
      sprintf(buf, "%%%02X", (unsigned char)c);
      encoded += buf;
    }
  }
  return encoded;
}

void sendTelegram(String message) {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  String url = "https://api.telegram.org/bot" + String(TG_TOKEN) +
               "/sendMessage?chat_id=" + String(TG_CHAT_ID) +
               "&text=" + urlEncode(message);
  http.begin(client, url);
  http.setTimeout(3000);
  http.GET();
  http.end();
}

void drawCenteredText(String text, int y, const GFXfont* font, uint16_t color) {
  tft.setFont(font);
  tft.setTextColor(color);
  int16_t x1, y1;
  uint16_t w, h;
  tft.getTextBounds(text, 0, y, &x1, &y1, &w, &h);
  tft.setCursor((320 - w) / 2, y);
  tft.print(text);
}

void updateDisplay() {
  tft.fillScreen(COL_WHITE);

  // Sleek Top Header
  tft.fillRect(0, 0, 320, 44, COL_BLACK);
  tft.setFont(&FreeSansBold12pt7b);
  tft.setTextColor(COL_WHITE);
  tft.setCursor(16, 29);
  tft.print("DOSEGUARD");

  tft.setFont(&FreeSans9pt7b);
  tft.setTextColor(COL_BORDER);
  tft.setCursor(228, 28);
  tft.print(cachedTime);

  // Medicine Info Section
  tft.setFont(&FreeSans9pt7b);
  tft.setTextColor(COL_GRAY);
  tft.setCursor(20, 68);
  tft.print("ACTIVE MEDICATION");

  tft.setFont(&FreeSansBold18pt7b);
  tft.setTextColor(COL_BLACK);
  tft.setCursor(20, 102);
  tft.print(medName);

  tft.setFont(&FreeSans9pt7b);
  tft.setTextColor(COL_GRAY);
  tft.setCursor(20, 126);
  tft.print("Daily Progress: " + String(dosesTaken) + " of " + String(dailyLimit));

  // Main Status Card
  if (alarmActive) {
    tft.fillRoundRect(16, 142, 288, 84, 14, COL_RED);
    drawCenteredText("WARNING - ALREADY TAKEN", 170, &FreeSans9pt7b, COL_WHITE);
    drawCenteredText("DOUBLE DOSE!", 208, &FreeSansBold18pt7b, COL_WHITE);
  } else if (dosesTaken >= dailyLimit) {
    tft.fillRoundRect(16, 142, 288, 84, 14, COL_GREEN);
    drawCenteredText("TODAY'S DOSE", 170, &FreeSans9pt7b, COL_WHITE);
    drawCenteredText("COMPLETED", 208, &FreeSansBold18pt7b, COL_WHITE);
  } else {
    tft.fillRoundRect(16, 142, 288, 84, 14, COL_BLACK);
    drawCenteredText("TODAY'S DOSE", 170, &FreeSans9pt7b, COL_BORDER);
    drawCenteredText("PENDING", 208, &FreeSansBold18pt7b, COL_WHITE);
  }
}

void beepBuzzer(int times, int durationMs) {
  for (int i = 0; i < times; i++) {
    tone(BUZZER_PIN, 1200);
    delay(durationMs);
    noTone(BUZZER_PIN);
    delay(100);
  }
}

void publishEvent(String eventName) {
  if (!mqtt.connected()) return;
  String payload = "{\"source\":\"esp32\",\"event\":\"" + eventName +
                   "\",\"count\":" + String(dosesTaken) +
                   ",\"time\":\"" + cachedTime + "\"}";
  mqtt.publish(statusTopic.c_str(), payload.c_str());
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];

  if (msg.indexOf("\"reset\"") >= 0) {
    dosesTaken = 0;
    alarmActive = false;
    updateDisplay();
  } else if (msg.indexOf("\"set_taken\"") >= 0) {
    dosesTaken = dailyLimit;
    alarmActive = false;
    updateDisplay();
  } else if (msg.indexOf("\"double_dose\"") >= 0) {
    alarmActive = true;
    updateDisplay();
    beepBuzzer(4, 220);
  } else if (msg.indexOf("\"config\"") >= 0) {
    int mStart = msg.indexOf("\"med\":\"");
    if (mStart >= 0) {
      mStart += 7;
      int mEnd = msg.indexOf("\"", mStart);
      if (mEnd > mStart) medName = msg.substring(mStart, mEnd);
    }
    int lStart = msg.indexOf("\"limit\":");
    if (lStart >= 0) {
      dailyLimit = msg.substring(lStart + 8).toInt();
      if (dailyLimit < 1) dailyLimit = 1;
    }
    updateDisplay();
  }
}

void tryReconnectMQTT() {
  String clientId = "doseguard_cyd_" + String(random(1000, 9999));
  if (mqtt.connect(clientId.c_str())) {
    mqtt.subscribe(cmdTopic.c_str());
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN_DOSE_PIN, INPUT_PULLUP);
  pinMode(BTN_RESET_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  tftSPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI, TFT_CS);
  tft.begin();
  tft.setRotation(1);

  tft.fillScreen(COL_WHITE);
  drawCenteredText("DOSEGUARD", 105, &FreeSansBold18pt7b, COL_BLACK);
  drawCenteredText("Connecting to Wi-Fi...", 140, &FreeSans9pt7b, COL_GRAY);

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(250);

  configTime(19800, 0, "pool.ntp.org");
  refreshTimeCache();

  statusTopic = "doseguard/" + String(DEVICE_ID) + "/status";
  cmdTopic    = "doseguard/" + String(DEVICE_ID) + "/cmd";

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  tryReconnectMQTT();

  updateDisplay();
}

void loop() {
  unsigned long now = millis();

  // Non-blocking MQTT reconnect (every 5s max)
  if (!mqtt.connected()) {
    if (now - lastMqttTry > 5000) {
      lastMqttTry = now;
      tryReconnectMQTT();
    }
  } else {
    mqtt.loop();
  }

  // Refresh clock every 15s (keeps button loop ultra-fast)
  if (now - lastTimeCheck > 15000) {
    lastTimeCheck = now;
    refreshTimeCache();
  }

  // 1. GREEN BUTTON (INSTANT EDGE DETECTION)
  bool doseState = digitalRead(BTN_DOSE_PIN);
  if (doseState == LOW && lastDoseState == HIGH && (now - lastDosePress > 300)) {
    lastDosePress = now;
    if (dosesTaken < dailyLimit) {
      dosesTaken++;
      alarmActive = false;
      updateDisplay();
      beepBuzzer(1, 140);
      publishEvent("taken");
      sendTelegram("DOSE COMPLETED: Grandpa took " + medName + " at " + cachedTime + ". Box is now locked until tomorrow.");
    } else {
      alarmActive = true;
      updateDisplay();
      publishEvent("double_dose");
      beepBuzzer(4, 220);
      sendTelegram("DOUBLE-DOSE ALERT! Grandpa pressed the box button a 2nd time at " + cachedTime + " for " + medName + ". Please call immediately!");
    }
  }
  lastDoseState = doseState;

  // 2. RED BUTTON (NEXT DAY RESET)
  bool resetState = digitalRead(BTN_RESET_PIN);
  if (resetState == LOW && lastResetState == HIGH && (now - lastResetPress > 300)) {
    lastResetPress = now;
    dosesTaken = 0;
    alarmActive = false;
    updateDisplay();
    publishEvent("reset");
  }
  lastResetState = resetState;
}