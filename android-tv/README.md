# GNPE Monitor TV

Aplikacja Android TV pokazująca status domowej sieci na jednym ekranie:
Flint 2, serwer HP, ThinkPad T490 i internet (ping do bramy ISP).

Nagłówek `DOM ● ONLINE godzina`, cztery karty jak u traderów,
alarm na cały ekran, odświeżanie co 2 sekundy, pilot OK odświeża ręcznie,
ekran się nie wygasza.

## Jak działa

Aplikacja to lekka powłoka WebView (Java) z dashboardem HTML/CSS/JS
w `app/src/main/assets/index.html`. Dane pobiera co 2 sekundy z usługi
JSON w sieci domowej:

```
http://192.168.8.112:8765/status.json
```

Adres usługi jest stałą `STATUS_URL` w `index.html` — zmień go na adres
swojej usługi. Format JSON opisany jest w kodzie dashboardu; usługa
zbierająca dane pochodzi z projektu
[gnpe-monitor](https://github.com/polsilv3r/gnpe-monitor).

## Budowanie

Bez Gradle: `build.sh` używa JDK 17 i Android SDK build-tools 34
(aapt2, javac, d8, zipalign, apksigner). Ścieżki narzędzi ustaw
w skrypcie pod siebie. Keystore generuje się lokalnie przy pierwszym
budowaniu i nie jest częścią repozytorium.

## Instalacja

APK z sekcji Releases zainstaluj na Android TV przez ADB:

```
adb connect <adres-tv>:5555
adb install -r gnpe-monitor-tv.apk
```

albo z pendrive'a po zezwoleniu na instalację z nieznanych źródeł.
