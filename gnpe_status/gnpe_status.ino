#include <WiFi.h>
#include <ArduinoOTA.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>

const char* WIFI_SSID = "WPISZ_NAZWE_SIECI";
const char* WIFI_PASS = "WPISZ_HASLO";
const char* OTA_PASS  = "WPISZ_HASLO_OTA";
const char* WERSJA = "gnpe v1.1";

#define TFT_SCLK 10
#define TFT_MOSI 11
#define TFT_CS   12
#define TFT_DC   13
#define TFT_RST  14
#define TFT_BL   15

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
String status = "Start...";
unsigned long ostatniRys = 0;

void rysuj() {
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_CYAN);
  tft.setTextSize(1);
  tft.setCursor(4, 2);
  tft.println("GNPE monitor");
  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(4, 14);
  tft.println(WERSJA);
  tft.setCursor(4, 28);
  if (WiFi.status() == WL_CONNECTED) {
    tft.setTextColor(ST77XX_GREEN);
    tft.println("WiFi OK");
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(4, 42);
    tft.println(WiFi.localIP().toString());
    tft.setCursor(4, 54);
    tft.print("RSSI ");
    tft.print(WiFi.RSSI());
    tft.println(" dBm");
  } else {
    tft.setTextColor(ST77XX_RED);
    tft.println("WiFi: laczenie...");
  }
  tft.setCursor(4, 66);
  tft.setTextColor(ST77XX_YELLOW);
  tft.println(status);
}

void setup() {
  Serial.begin(115200);
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_MINI160x80_PLUGIN);
  tft.setRotation(3);
  rysuj();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  ArduinoOTA.setHostname("gnpe");
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([]() { status = "OTA: wgrywanie..."; rysuj(); });
  ArduinoOTA.onEnd([]() { status = "OTA: gotowe"; rysuj(); });
  ArduinoOTA.onError([](ota_error_t e) { status = "OTA blad"; rysuj(); });
  ArduinoOTA.begin();
  status = "OTA gotowe";
}

void loop() {
  ArduinoOTA.handle();
  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long proba = 0;
    if (millis() - proba > 10000) { proba = millis(); WiFi.reconnect(); }
  }
  if (millis() - ostatniRys > 2000) { ostatniRys = millis(); rysuj(); }
  delay(10);
}
