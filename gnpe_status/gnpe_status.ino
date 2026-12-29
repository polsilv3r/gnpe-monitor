// GNPE Monitor v2.2
// Dongle GNPE Pocket-Dongle-S3 (ESP32-S3 N16R8, ST7735 160x80).
//
// Ekrany (rotacja co 5 s, kropki na dole, przycisk BOOT na GPIO0):
//   1. Podsumowanie: DOM, godzina, HP / Flint 2 / Internet ONLINE-OFFLINE
//   2. Serwer HP: uptime, CPU, wolny RAM, wolny dysk C:
//   3. Router i internet: Flint 2 uptime, pingi, WAN dol/gora, klienci
//   4. Alarm na caly ekran: HP/Flint offline, brak internetu,
//      RAM HP < 0,5 GB, dysk C: < 10 GB. Krotkie BOOT chowa alarm
//      na 10 minut, dlugie BOOT zatrzymuje/wznawia rotacje.
//   5. OFF (poza rotacja, tylko recznie krotkim BOOT): przytrzymanie
//      BOOT przez ok. 1,8 s usypia dongle w glebokim snie (ekran
//      i Wi-Fi wylaczone). Krotkie BOOT budzi go z powrotem.
//
// Dane pobierane co 10 s jako JSON z uslugi na HP
// (server/gnpe_monitor_server.py). Gdy usluga nie odpowiada, dongle
// sam sprawdza polaczenie TCP z routerem i pokazuje OFFLINE zamiast
// zamrozonych danych.
//
// WAZNE: wyswietlacz tego dongle'a wymaga INITR_MINI160x80_PLUGIN.
// Zwykle INITR_MINI160x80 odwraca kolory i zostawia smieci na dole.

#include <WiFi.h>
#include <ArduinoOTA.h>
#include <HTTPClient.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <esp_sleep.h>
#include <driver/gpio.h>

const char* WIFI_SSID = "WPISZ_NAZWE_SIECI";
const char* WIFI_PASS = "WPISZ_HASLO";
const char* OTA_PASS  = "WPISZ_HASLO_OTA";
const char* WERSJA = "gnpe v2.2";

const char* STATUS_URL = "http://192.168.8.112:8765/status.json";
const char* FLINT_IP = "192.168.8.1";

#define TFT_SCLK 10
#define TFT_MOSI 11
#define TFT_CS   12
#define TFT_DC   13
#define TFT_RST  14
#define TFT_BL   15
#define BOOT_PIN 0

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);

// --- dane z uslugi HP -------------------------------------------------------
struct Dane {
  String czas = "--:--";
  int hpUptimeD = -1;
  int hpCpu = -1;
  float hpRamFree = -1;
  float hpRamTotal = -1;
  int hpDiskFree = -1;
  bool flintOnline = false;
  int flintPing = -1;
  bool internetOnline = false;
  bool internetZnany = false;
  int internetPing = -1;
  int flintUptimeD = -1;
  int flintClients = -1;
  float wanDown = -1;
  float wanUp = -1;
  bool t490Online = false;
  int t490UptimeD = -1;
  int t490Cpu = -1;
  float t490RamFree = -1;
  float t490RamTotal = -1;
  float t490DiskFree = -1;
  String t490Disk2Letter = "";
  float t490Disk2Free = -1;
  int t490Battery = -1;
  bool t490Charging = false;
  bool alarm = false;
  String alarmText = "";
  String alarmSince = "";
};
Dane dane;
bool mamDane = false;
bool hpOnline = false;
int bledyPobierania = 0;
unsigned long ostatniFetch = 0;
unsigned long ostatniSukces = 0;
String ostatniPayload = "";

// --- stan ekranu ------------------------------------------------------------
int ekran = 0;                 // 0 podsumowanie, 1 HP, 2 T490, 3 Flint, 4 OFF
bool rotacjaPauza = false;
unsigned long ostatniaZmianaEkranu = 0;
bool brudnyEkran = true;

String alarmAktualny = "";     // tekst aktywnego alarmu, "" = brak
String alarmOd = "";           // "od 22:30" albo "trwa 3 min"
unsigned long alarmHpOdMs = 0; // poczatek alarmu HP OFFLINE (millis)
unsigned long alarmUkrytyDo = 0;
String alarmUkrytyTekst = "";

// --- pomocnicze rysowanie ---------------------------------------------------
void tekst(int x, int y, int rozmiar, uint16_t kolor, const String& s) {
  tft.setTextSize(rozmiar);
  tft.setTextColor(kolor);
  tft.setCursor(x, y);
  tft.print(s);
}

void tekstPrawo(int y, int rozmiar, uint16_t kolor, const String& s) {
  int szer = (int)s.length() * 6 * rozmiar;
  tekst(160 - 4 - szer, y, rozmiar, kolor, s);
}

void tekstSrodek(int y, int rozmiar, uint16_t kolor, const String& s) {
  int szer = (int)s.length() * 6 * rozmiar;
  tekst((160 - szer) / 2, y, rozmiar, kolor, s);
}

String liczba(int v, const char* jednostka) {
  if (v < 0) return "---";
  return String(v) + jednostka;
}

String liczbaF(float v, const char* jednostka) {
  if (v < 0) return "---";
  return String(v, 1) + jednostka;
}

bool alarmWidoczny() {
  return alarmAktualny.length() > 0 && millis() >= alarmUkrytyDo;
}

void rysujKropki() {
  for (int i = 0; i < 5; i++) {
    int x = 56 + i * 12;
    if (i == ekran) tft.fillCircle(x, 74, 3, ST77XX_WHITE);
    else tft.drawCircle(x, 74, 3, 0x8410);
  }
  if (rotacjaPauza) tekst(4, 70, 1, ST77XX_YELLOW, "II");
  if (alarmAktualny.length() > 0 && !alarmWidoczny())
    tft.fillCircle(152, 74, 3, ST77XX_RED);
  tekstPrawo(70, 1, 0x8410, "v2.2");
}

void wierszStatusu(int y, const char* etykieta, bool online, bool znany,
                   const String& wartosc) {
  uint16_t kolor = !znany ? 0x8410 : (online ? ST77XX_GREEN : ST77XX_RED);
  tft.fillCircle(8, y + 4, 3, kolor);
  tekst(16, y, 1, ST77XX_WHITE, etykieta);
  tekstPrawo(y, 1, kolor, wartosc);
}

void rysujPodsumowanie() {
  tekst(4, 2, 2, ST77XX_CYAN, "DOM");
  tekstPrawo(2, 2, ST77XX_WHITE, dane.czas);
  if (WiFi.status() != WL_CONNECTED) {
    tekstSrodek(34, 1, ST77XX_YELLOW, "WiFi: laczenie...");
    return;
  }
  wierszStatusu(22, "HP", hpOnline, true,
                hpOnline ? "ONLINE" : "OFFLINE");
  wierszStatusu(34, "Flint 2", dane.flintOnline, true,
                dane.flintOnline ? "ONLINE" : "OFFLINE");
  wierszStatusu(46, "T490", dane.t490Online, hpOnline,
                !hpOnline ? "---" : dane.t490Online ? "ONLINE" : "OFFLINE");
  String internet = !dane.internetZnany ? "---"
                    : dane.internetOnline ? liczba(dane.internetPing, " ms")
                                          : "OFFLINE";
  wierszStatusu(58, "Internet", dane.internetOnline, dane.internetZnany,
                internet);
}

void rysujHp() {
  tekst(4, 2, 2, ST77XX_CYAN, "SERWER HP");
  if (!hpOnline) {
    tekstSrodek(32, 2, ST77XX_RED, "OFFLINE");
    tekstSrodek(54, 1, 0x8410, "brak danych z uslugi");
    return;
  }
  tekstPrawo(6, 1, 0x8410, liczba(dane.hpUptimeD, "d"));
  tekst(4, 26, 1, ST77XX_WHITE, "CPU");
  tekstPrawo(26, 1, ST77XX_WHITE, liczba(dane.hpCpu, "%"));
  tekst(4, 38, 1, ST77XX_WHITE, "RAM wolny");
  String ram = dane.hpRamFree < 0 ? "---"
               : String(dane.hpRamFree, 1) + "/" +
                     String(dane.hpRamTotal, 1) + " GB";
  uint16_t kolorRam = (dane.hpRamFree >= 0 && dane.hpRamFree < 0.5)
                          ? ST77XX_RED : ST77XX_WHITE;
  tekstPrawo(38, 1, kolorRam, ram);
  tekst(4, 50, 1, ST77XX_WHITE, "Dysk C:");
  uint16_t kolorDysk = (dane.hpDiskFree >= 0 && dane.hpDiskFree < 10)
                           ? ST77XX_RED : ST77XX_WHITE;
  tekstPrawo(50, 1, kolorDysk,
             dane.hpDiskFree < 0 ? "---"
                                 : String(dane.hpDiskFree) + " GB wolne");
}

void rysujT490() {
  tekst(4, 2, 2, ST77XX_CYAN, "T490");
  if (!dane.t490Online) {
    tekstSrodek(32, 2, ST77XX_RED, "OFFLINE");
    tekstSrodek(54, 1, 0x8410, hpOnline ? "agent nie odpowiada" : "brak danych z uslugi");
    return;
  }
  tekstPrawo(6, 1, 0x8410, liczba(dane.t490UptimeD, "d"));
  tekst(4, 22, 1, ST77XX_WHITE, "CPU");
  tekstPrawo(22, 1, ST77XX_WHITE, liczba(dane.t490Cpu, "%"));
  tekst(4, 32, 1, ST77XX_WHITE, "RAM wolny");
  String ram = dane.t490RamFree < 0 ? "---"
               : String(dane.t490RamFree, 1) + "/" +
                     String(dane.t490RamTotal, 1) + " GB";
  tekstPrawo(32, 1, ST77XX_WHITE, ram);
  tekst(4, 42, 1, ST77XX_WHITE, "Dysk C:");
  uint16_t kolorDysk = (dane.t490DiskFree >= 0 && dane.t490DiskFree < 10)
                           ? ST77XX_RED : ST77XX_WHITE;
  tekstPrawo(42, 1, kolorDysk,
             dane.t490DiskFree < 0 ? "---"
                                   : String(dane.t490DiskFree, 1) + " GB wolne");
  if (dane.t490Disk2Letter.length() > 0) {
    tekst(4, 52, 1, ST77XX_WHITE, "Dysk " + dane.t490Disk2Letter);
    uint16_t kolorDysk2 = (dane.t490Disk2Free >= 0 && dane.t490Disk2Free < 10)
                             ? ST77XX_RED : ST77XX_WHITE;
    tekstPrawo(52, 1, kolorDysk2,
               dane.t490Disk2Free < 0 ? "---"
                                      : String(dane.t490Disk2Free, 1) + " GB wolne");
  }
  tekst(4, 62, 1, ST77XX_WHITE, "Bateria");
  String bat = dane.t490Battery < 0 ? "---"
               : String(dane.t490Battery) + "%" +
                     (dane.t490Charging ? " laduje" : "");
  tekstPrawo(62, 1, ST77XX_WHITE, bat);
}

void rysujFlint() {
  tekst(4, 2, 2, ST77XX_CYAN, "FLINT 2");
  tekstPrawo(6, 1, 0x8410, liczba(dane.flintUptimeD, "d"));
  tekst(4, 24, 1, ST77XX_WHITE, "Status");
  tekstPrawo(24, 1, dane.flintOnline ? ST77XX_GREEN : ST77XX_RED,
             dane.flintOnline ? "ONLINE" : "OFFLINE");
  tekst(4, 34, 1, ST77XX_WHITE, "Ping routera");
  tekstPrawo(34, 1, ST77XX_WHITE, liczba(dane.flintPing, " ms"));
  tekst(4, 44, 1, ST77XX_WHITE, "Internet");
  tekstPrawo(44, 1, ST77XX_WHITE,
             dane.internetZnany ? liczba(dane.internetPing, " ms") : "---");
  tekst(4, 54, 1, ST77XX_WHITE, "WAN d/u");
  String wan = (dane.wanDown < 0 || dane.wanUp < 0)
                   ? "---"
                   : String(dane.wanDown, 1) + "/" + String(dane.wanUp, 1) +
                         " Mb/s";
  tekstPrawo(54, 1, ST77XX_WHITE, wan);
  tekst(4, 64, 1, ST77XX_WHITE, "Klienci WiFi");
  tekstPrawo(64, 1, ST77XX_WHITE,
             dane.flintClients < 0 ? "---"
                                   : "~" + String(dane.flintClients));
}

int postepOff = 0;  // 0-100, pasek przytrzymania BOOT na ekranie OFF

void rysujOff() {
  tekstSrodek(10, 3, ST77XX_RED, "OFF");
  tekstSrodek(42, 1, ST77XX_WHITE, "przytrzymaj BOOT");
  tekstSrodek(53, 1, 0x8410, "aby wylaczyc dongle");
  tft.drawRect(20, 64, 120, 6, 0x8410);
  if (postepOff > 0)
    tft.fillRect(21, 65, (118 * postepOff) / 100, 4, ST77XX_RED);
}

void rysujAlarm() {
  tft.drawRect(0, 0, 160, 80, ST77XX_RED);
  tft.drawRect(1, 1, 158, 78, ST77XX_RED);
  tekstSrodek(6, 2, ST77XX_RED, "ALARM");
  // zawijanie tekstu alarmu na linie do 24 znakow
  String reszta = alarmAktualny;
  int y = 28;
  while (reszta.length() > 0 && y <= 42) {
    String linia = reszta;
    if ((int)reszta.length() > 24) {
      int ciecie = reszta.lastIndexOf(' ', 24);
      if (ciecie <= 0) ciecie = 24;
      linia = reszta.substring(0, ciecie);
      reszta = reszta.substring(ciecie + 1);
    } else {
      reszta = "";
    }
    tekstSrodek(y, 1, ST77XX_WHITE, linia);
    y += 11;
  }
  if (alarmOd.length() > 0) tekstSrodek(52, 1, ST77XX_YELLOW, alarmOd);
  tekstSrodek(66, 1, 0x8410, "BOOT: ukryj 10 min");
}

void rysuj() {
  tft.fillScreen(ST77XX_BLACK);
  if (alarmWidoczny()) {
    rysujAlarm();
  } else {
    if (ekran == 0) rysujPodsumowanie();
    else if (ekran == 1) rysujHp();
    else if (ekran == 2) rysujT490();
    else if (ekran == 3) rysujFlint();
    else rysujOff();
    rysujKropki();
  }
  brudnyEkran = false;
}

// --- parsowanie JSON (proste, bez bibliotek) --------------------------------
float jsonFloat(const String& json, const char* klucz, float domyslna) {
  String wzor = String("\"") + klucz + "\":";
  int i = json.indexOf(wzor);
  if (i < 0) return domyslna;
  return json.substring(i + wzor.length()).toFloat();
}

int jsonInt(const String& json, const char* klucz, int domyslna) {
  float v = jsonFloat(json, klucz, domyslna);
  return (int)v;
}

String jsonString(const String& json, const char* klucz) {
  String wzor = String("\"") + klucz + "\": \"";
  int i = json.indexOf(wzor);
  if (i < 0) {
    wzor = String("\"") + klucz + "\":\"";
    i = json.indexOf(wzor);
    if (i < 0) return "";
  }
  int start = i + wzor.length();
  int koniec = json.indexOf('"', start);
  if (koniec < 0) return "";
  return json.substring(start, koniec);
}

bool sprawdzFlintTcp() {
  WiFiClient klient;
  bool ok = klient.connect(FLINT_IP, 80, 800);
  klient.stop();
  return ok;
}

void aktualizujAlarm() {
  String nowy = "";
  String od = "";
  if (WiFi.status() == WL_CONNECTED && !hpOnline && bledyPobierania >= 2) {
    nowy = "HP OFFLINE";
    if (alarmHpOdMs == 0) alarmHpOdMs = millis();
    unsigned long minuty = (millis() - alarmHpOdMs) / 60000;
    od = "trwa " + String(minuty) + " min";
  } else {
    alarmHpOdMs = 0;
    if (hpOnline && dane.alarm) {
      nowy = dane.alarmText;
      od = dane.alarmSince.length() > 0 ? "od " + dane.alarmSince : "";
    }
  }
  if (nowy != alarmAktualny) {
    // nowy alarm zawsze pokazuje sie od razu, nawet po ukryciu poprzedniego
    if (nowy != alarmUkrytyTekst) alarmUkrytyDo = 0;
    alarmAktualny = nowy;
    brudnyEkran = true;
  }
  if (od != alarmOd) {
    alarmOd = od;
    if (alarmWidoczny()) brudnyEkran = true;
  }
}

void pobierzDane() {
  ostatniFetch = millis();
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  http.setTimeout(2500);
  bool ok = false;
  if (http.begin(STATUS_URL)) {
    int kod = http.GET();
    if (kod == 200) {
      String payload = http.getString();
      dane.czas = jsonString(payload, "czas");
      dane.hpUptimeD = jsonInt(payload, "hp_uptime_d", -1);
      dane.hpCpu = jsonInt(payload, "hp_cpu", -1);
      dane.hpRamFree = jsonFloat(payload, "hp_ram_free_gb", -1);
      dane.hpRamTotal = jsonFloat(payload, "hp_ram_total_gb", -1);
      dane.hpDiskFree = jsonInt(payload, "hp_disk_free_gb", -1);
      dane.flintOnline = jsonInt(payload, "flint_online", 0) == 1;
      dane.flintPing = jsonInt(payload, "flint_ping_ms", -1);
      dane.internetOnline = jsonInt(payload, "internet_online", 0) == 1;
      dane.internetZnany = true;
      dane.internetPing = jsonInt(payload, "internet_ping_ms", -1);
      dane.flintUptimeD = jsonInt(payload, "flint_uptime_d", -1);
      dane.flintClients = jsonInt(payload, "flint_clients", -1);
      dane.wanDown = jsonFloat(payload, "wan_down", -1);
      dane.wanUp = jsonFloat(payload, "wan_up", -1);
      dane.t490Online = jsonInt(payload, "t490_online", 0) == 1;
      dane.t490UptimeD = jsonInt(payload, "t490_uptime_d", -1);
      dane.t490Cpu = jsonInt(payload, "t490_cpu", -1);
      dane.t490RamFree = jsonFloat(payload, "t490_ram_free_gb", -1);
      dane.t490RamTotal = jsonFloat(payload, "t490_ram_total_gb", -1);
      dane.t490DiskFree = jsonFloat(payload, "t490_disk_free_gb", -1);
      dane.t490Disk2Letter = jsonString(payload, "t490_disk2_letter");
      dane.t490Disk2Free = jsonFloat(payload, "t490_disk2_free_gb", -1);
      dane.t490Battery = jsonInt(payload, "t490_battery_pct", -1);
      dane.t490Charging = jsonInt(payload, "t490_battery_charging", 0) == 1;
      dane.alarm = jsonInt(payload, "alarm", 0) == 1;
      dane.alarmText = jsonString(payload, "alarm_text");
      dane.alarmSince = jsonString(payload, "alarm_since");
      if (payload != ostatniPayload) {
        ostatniPayload = payload;
        brudnyEkran = true;
      }
      ok = true;
    }
    http.end();
  }
  if (ok) {
    mamDane = true;
    hpOnline = true;
    bledyPobierania = 0;
    ostatniSukces = millis();
  } else {
    bledyPobierania++;
    if (bledyPobierania >= 2) {
      if (hpOnline) brudnyEkran = true;
      hpOnline = false;
      // HP/usluga nie odpowiada: sam sprawdz router, nie pokazuj starych danych
      dane.flintOnline = sprawdzFlintTcp();
      dane.flintPing = -1;
      dane.internetZnany = false;
      dane.flintUptimeD = -1;
      dane.flintClients = -1;
      dane.wanDown = -1;
      dane.wanUp = -1;
      dane.t490Online = false;
      ostatniPayload = "";
      brudnyEkran = true;
    }
  }
  aktualizujAlarm();
}

// --- przycisk BOOT ------------------------------------------------------------
bool bootWcisniety = false;
unsigned long bootOd = 0;
bool bootDlugiObsluzony = false;

void usypiaj() {
  tft.fillScreen(ST77XX_BLACK);
  tekstSrodek(34, 1, ST77XX_YELLOW, "Wylaczanie...");
  delay(600);
  tft.enableDisplay(false);
  digitalWrite(TFT_BL, LOW);
  // trzymaj podswietlenie zgaszone takze w glebokim snie
  gpio_hold_en(GPIO_NUM_15);
  gpio_deep_sleep_hold_en();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  // budzenie krotkim nacisnieciem BOOT (GPIO0 w stanie niskim)
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);
  esp_deep_sleep_start();
}

void obsluzBoot() {
  bool wcisniety = digitalRead(BOOT_PIN) == LOW;
  unsigned long teraz = millis();
  bool ekranOff = (ekran == 4 && !alarmWidoczny());
  if (wcisniety && !bootWcisniety) {
    bootWcisniety = true;
    bootOd = teraz;
    bootDlugiObsluzony = false;
  } else if (wcisniety && bootWcisniety && !bootDlugiObsluzony) {
    unsigned long trzymany = teraz - bootOd;
    if (ekranOff) {
      int nowyPostep = trzymany >= 1800 ? 100 : (int)(trzymany * 100 / 1800);
      if (nowyPostep != postepOff) {
        postepOff = nowyPostep;
        brudnyEkran = true;
      }
      if (trzymany >= 1800) usypiaj();
    } else if (trzymany >= 800) {
      bootDlugiObsluzony = true;
      rotacjaPauza = !rotacjaPauza;
      ostatniaZmianaEkranu = teraz;
      brudnyEkran = true;
    }
  } else if (!wcisniety && bootWcisniety) {
    bootWcisniety = false;
    if (postepOff != 0) {
      postepOff = 0;
      brudnyEkran = true;
    }
    if (!bootDlugiObsluzony && teraz - bootOd >= 30 &&
        !(ekranOff && teraz - bootOd >= 800)) {
      if (alarmWidoczny()) {
        alarmUkrytyDo = teraz + 10UL * 60UL * 1000UL;
        alarmUkrytyTekst = alarmAktualny;
        ekran = 0;
      } else {
        ekran = (ekran + 1) % 5;
      }
      ostatniaZmianaEkranu = teraz;
      brudnyEkran = true;
    }
  }
}

// --- glowny program -----------------------------------------------------------
void setup() {
  Serial.begin(115200);
  gpio_hold_dis(GPIO_NUM_15);
  gpio_deep_sleep_hold_dis();
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  pinMode(BOOT_PIN, INPUT_PULLUP);
  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_MINI160x80_PLUGIN);
  tft.setRotation(3);
  rysuj();
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  ArduinoOTA.setHostname("gnpe");
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([]() {
    tft.fillScreen(ST77XX_BLACK);
    tekstSrodek(30, 1, ST77XX_YELLOW, "OTA: wgrywanie...");
  });
  ArduinoOTA.onEnd([]() {
    tft.fillScreen(ST77XX_BLACK);
    tekstSrodek(30, 1, ST77XX_GREEN, "OTA: gotowe");
  });
  ArduinoOTA.onError([](ota_error_t e) {
    tft.fillScreen(ST77XX_BLACK);
    tekstSrodek(30, 1, ST77XX_RED, "OTA blad");
    brudnyEkran = true;
  });
  ArduinoOTA.begin();
  ostatniaZmianaEkranu = millis();
}

void loop() {
  ArduinoOTA.handle();
  unsigned long teraz = millis();

  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long proba = 0;
    if (teraz - proba > 10000) {
      proba = teraz;
      WiFi.reconnect();
      brudnyEkran = true;
    }
  } else if (ostatniFetch == 0 || teraz - ostatniFetch >= 10000) {
    pobierzDane();
    teraz = millis();
  }

  obsluzBoot();

  // alarm ukryty na 10 min wraca sam po uplywie czasu
  static bool bylWidocznyAlarm = false;
  bool jestWidocznyAlarm = alarmWidoczny();
  if (jestWidocznyAlarm != bylWidocznyAlarm) {
    bylWidocznyAlarm = jestWidocznyAlarm;
    brudnyEkran = true;
  }

  if (!rotacjaPauza && !alarmWidoczny() && ekran < 4 &&
      teraz - ostatniaZmianaEkranu >= 5000) {
    ekran = (ekran + 1) % 4;
    ostatniaZmianaEkranu = teraz;
    brudnyEkran = true;
  }

  if (brudnyEkran) rysuj();
  delay(10);
}
