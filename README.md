# GNPE Monitor

Firmware statusowy dla dongle'a **GNPE Pocket-Dongle-S3** (ESP32-S3 N16R8:
16 MB flash, 8 MB PSRAM) z kolorowym wyświetlaczem ST7735 160×80.
Docelowo dongle ma być małym monitorem domowego serwera HP i routera
Flint 2, stojącym na osobnej ładowarce USB.

## Co pokazuje wersja v1.1

Pierwszy ekran — status urządzenia, na czarnym tle:

- tytuł „GNPE monitor” i wersję firmware,
- stan połączenia Wi-Fi,
- adres IP przydzielony przez router,
- siłę sygnału Wi-Fi (RSSI w dBm),
- gotowość do aktualizacji OTA.

Aktualizacje wgrywa się przez Wi-Fi (ArduinoOTA, hostname `gnpe`),
bez podłączania dongle'a kablem USB.

## Sprzęt i piny wyświetlacza

GNPE ma inną rozpiskę pinów ekranu niż LilyGO T-Dongle-S3, więc gotowe
firmware pod LilyGO nie pokaże na nim obrazu. Piny ST7735 w tym projekcie:

| Sygnał | GPIO |
| ------ | ---- |
| SCLK   | 10   |
| MOSI   | 11   |
| CS     | 12   |
| DC     | 13   |
| RST    | 14   |
| BL     | 15   |

Ważna uwaga o wyświetlaczu: ten egzemplarz panelu wymaga inicjalizacji
`INITR_MINI160x80_PLUGIN` z biblioteki Adafruit ST7735. Zwykłe
`INITR_MINI160x80` daje odwrócone kolory (białe tło zamiast czarnego)
i kolorowy, „spikselowany” pasek na dole ekranu, bo panel ma inny offset
(26/1 zamiast 24/0) i wymaga włączonej inwersji kolorów.

## Wersje

- **v1** — pierwszy firmware: ekran statusu (nazwa, wersja, Wi-Fi, IP,
  RSSI) i gotowość OTA. Przed wgraniem wykonano pełną kopię oryginalnego
  flasha (16 MB), więc powrót do stanu fabrycznego jest możliwy.
- **v1.1** — poprawka wyświetlacza: inicjalizacja
  `INITR_MINI160x80_PLUGIN` (prawdziwie czarne tło, brak złych pikseli
  na dole) i przesunięcie wierszy tekstu w górę, żeby ostatni napis
  nie wychodził poza dolną krawędź ekranu. Wgrana na urządzenie przez OTA
  i potwierdzona na żywo.
- **v2.0** — monitor HP i Flint 2: cztery ekrany z rotacją, alarm,
  usługa JSON na HP. Wgrana przez OTA i potwierdzona na żywo
  (ekrany i przycisk BOOT).
- **v2.1** — dodatkowy ekran OFF poza rotacją: przytrzymanie BOOT
  przez ok. 1,8 s (z paskiem postępu) usypia dongle w głębokim śnie
  (ekran i Wi-Fi wyłączone), krótkie BOOT budzi go z powrotem.
  Potwierdzona na żywo.
- **v2.2** — ekran laptopa ThinkPad T490: uptime, CPU, wolny RAM,
  wolne miejsce na obu dyskach i bateria z ładowaniem. Dane daje mały
  agent PowerShella na T490 (`t490-agent/`, JSON na porcie 8766 tylko
  w sieci lokalnej), a usługa na HP dokłada je do swojego JSON-a.
  Na ekranie podsumowania doszedł czwarty wiersz T490 z kropką
  statusu; wyłączony T490 pokazuje tylko OFFLINE, bez alarmu.
  Potwierdzona na żywo.
- **v2.3** — kolejność rotacji ekranów: DOM, Flint 2, Serwer HP, T490.
  Reszta bez zmian.

## Ekrany monitora (v2.3)

Rotacja co 5 sekund z kropkami na dole; krótkie naciśnięcie BOOT
(GPIO0) przełącza ekran, długie zatrzymuje rotację:

1. **Podsumowanie** — godzina oraz status HP, Flint 2, T490
   i internetu z pingiem.
2. **Router i internet** — uptime Flint 2, bieżąca prędkość WAN
   (down/up w Mb/s, średnia z ostatnich 10 sekund), liczba klientów
   Wi-Fi, ping.
3. **Serwer HP** — uptime, CPU, wolny RAM, wolne miejsce na dysku.
4. **T490** — uptime, CPU, wolny RAM, wolne miejsce na obu dyskach,
   bateria i ładowanie. Wyłączony pokazuje tylko OFFLINE, bez alarmu.
5. **Alarm na cały ekran** — tylko przy czymś ważnym: HP lub router offline,
   brak internetu, mało wolnego RAM albo miejsca na dysku. Alarm przerywa
   rotację; krótkie BOOT chowa go na 10 minut.

Poza rotacją jest jeszcze ekran **OFF** (tylko ręcznie, krótkimi
naciśnięciami BOOT): przytrzymanie BOOT przez ok. 1,8 s usypia dongle
w głębokim śnie — ekran i Wi-Fi wyłączone, pobór prądu znikomy.
Krótkie naciśnięcie BOOT budzi go na ekran podsumowania. W głębokim
śnie OTA nie działa, więc przed aktualizacją trzeba go obudzić.


## Kompilacja

- Arduino / arduino-cli, rdzeń ESP32 (testowane na 3.3.12),
- płytka: ESP32-S3, 16 MB flash, PSRAM OPI, USB CDC on boot,
  schemat partycji domyślny (`PartitionScheme=default`),
- biblioteki: Adafruit GFX, Adafruit ST7735 and ST7789.

Przed kompilacją wpisz własne dane w miejsce placeholderów na górze
`gnpe_status/gnpe_status.ino`:

```cpp
const char* WIFI_SSID = "WPISZ_NAZWE_SIECI";
const char* WIFI_PASS = "WPISZ_HASLO";
const char* OTA_PASS  = "WPISZ_HASLO_OTA";
```

**Nigdy nie commituj prawdziwych haseł do repozytorium.** W tym repo
są wyłącznie placeholdery; prawdziwe dane zostają tylko lokalnie
na komputerze budującym firmware.

## Wersja v2.0

Cztery ekrany monitora HP i Flint 2 z rotacją co 5 sekund i kropkami
na dole; krótkie BOOT (GPIO0) = następny ekran, długie = pauza rotacji,
alarm na cały ekran przerywa rotację (krótkie BOOT chowa go na 10 minut).
Progi alarmu: RAM HP < 0,5 GB, dysk C: < 10 GB, HP/Flint offline,
brak internetu.

Dane wystawia usługa `server/gnpe_monitor_server.py` na HP
(`http://192.168.8.112:8765/status.json`, tylko biblioteka standardowa
Pythona, autostart z Zadania harmonogramu Windows). Dane routera
(uptime, liczba klientów Wi-Fi z list skojarzonych stacji rax0/ra0,
prędkość WAN z liczników fizycznego portu `eth1` — liczniki interfejsu
`pppoe-wan` nie widzą ruchu przyspieszonego sprzętowo i pokazują
wartości bliskie zeru) usługa pobiera przez SSH kluczem
ograniczonym na routerze opcją `command=` do jednego polecenia
tylko-do-odczytu.
