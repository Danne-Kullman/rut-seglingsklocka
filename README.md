# RUT Seglingsklocka och simulator

RUT 1-3 visar NMEA 0183-instrumentdata på en Waveshare ESP32-S3-Touch-AMOLED-2.06.
Gotlandssimulatorn genererar data på Raspberry Pi för prov med Signal K och klockan.

Projektet är skapat utifrån en ide i ett annat projekt men när jag väl hade hårdvaran så började jag från början. Det som ligger i min plan är att bygga för en annan klocka med bättre tålighet och vattenskydd samt att bygga en ESP32-baserad gateway mellan NMEA2000 och WiFi. 

Tänkt ny hårdvara:

https://lilygo.cc/products/t-watch-ultra?srsltid=AY6E960iwPtgytISI6SbFjLYFJAgJlK39qlkSznXJBmCc-RnIrnxRZOP&_su_rec=0Lq6txJWWycFM4LugkEYlG8bMBGgKhjH9zecR2WPl1uvL3HRuFYGgfBa-4odrNwNO-KHP-Ox-9xxznmboXDZVk4A9R0IiCq4107aCocnSv9Ccfp_v7XGRqHBdwB6Z7MIGMc0mQGJifV_jHbXlFGEkmFo6G-1cnuHNRdp_UBuopYDxYlIpYfOYc2nDWecfADXPdB84qQxujz7VaJcL_R-oeYLPioJ7sliZhnLILZzmH1YrQHtyIW5raYtiCev7NQgjn1NQ3_SS4Nz6GC4TouEaXRU1QjjZaR10e0Lio6Ws29WYjRyxp4-kZnVYlvGbWRIXljARA&_su_rec_id=83b41749-e0ee-4ee7-be65-c0128f46bd59-1797010977

Display och gateway
https://www.waveshare.com/esp32-s3-touch-lcd-4.htm?srsltid=AY6E961T7YR_lepFYTjnnboUBNUTa4LKqh_uwr2WQQHsFDMZszDDMkT_

Nästa steg:
Buggrättning.
Firmware för gateway som hämtar NMEA2000 från bus till WiFi. 
BLE anslutning från Victron-enheter som MNEA-data på WiFi och NMEA2000. 


## Kom igång

1. Öppna `Seglingsklocka_RUT_1-3.code-workspace` i VS Code eller följ [Arduino IDE-guiden](docs/FIRMWARE.md).
2. Kopiera Wi-Fi-mallen i sketchmappen till `wifi_config.h` och ange ditt nätverk.
3. Bygg med ESP32 3.3.12 och ladda upp via USB enligt [firmwareguiden](docs/FIRMWARE.md).
4. Följ [simulatorguiden](docs/SIMULATOR.md) för Raspberry Pi eller kör `python3 simulator/gotland.py --preview` för ett lokalt NMEA-prov.
5. Starta vid behov `python3 scripts/ap_debug_server.py` på Pi:n för [AP-simulering](docs/AUTOPILOT_DEBUG.md).

## Klockans vyer

| Läge | Innehåll |
| --- | --- |
| RACE | STW, COG, AWA, AWS, TWA och TWS |
| CUISE | SOG, COG, TWS, TWA, djup och vattentemperatur |
| AP | COG och testknappar för kursändring och slag |
| AP AV/PA | Simulerad AUTO/STANDBY och KURS/VIND |
| STATUS/DEBUG | Nätverk, anslutning, strömval och händelser |
| Klockläge | Datum/tid med Wi-Fi avstängt |

Kort BOOT-tryck byter läge och kan tysta ett aktivt larm. Håll BOOT ungefär
två sekunder för klockläge. Kort PWR-tryck växlar ljusstyrka. Tryck på ett
instrumentfält för att förstora det.

## Anslutningar

| Funktion | Transport |
| --- | --- |
| Instrument till klockan | `rut.local:10110` via TCP |
| AP-debug från klockan | `rut.local:10111` via TCP |
| Simulator till Signal K | UDP 10111 |
| Signal K webb | http://rut.local:3000 |
| Simulatorkarta | http://rut.local:8088 |
| NTP-exempel | UDP 123 på 192.168.50.1 |

## Verifiering och publicering

```bash
python3 tools/check_package.py --require-board-support
python3 -m unittest discover -s tests -v
```

GitHub Actions kör paketkontroller, TCP-tester och ett separat ESP32-bygge.
Se [verifieringsplanen](docs/VERIFIERING.md) för installation och hårdvaruprov.
Byggverktyg, ESP32-kärnan, Arduino-biblioteken och Signal K installeras enligt guiderna.
Paketet innehåller projektets källkod och simulatorns installationsskript.

- [Publicera på GitHub](docs/GITHUB.md)
- [Demonstrera projektet](docs/DEMO.md)
- [Installera Arduino-biblioteken](docs/FIRMWARE.md#arduino-ide)

## Liknande projekt och inspiration


Följande fristående GitHub-projekt är relevanta för fortsatt utveckling av RUT:s seglingsklocka, instrumentdisplayer och anslutning till båtens nätverk.

| Projekt | Plattform och anslutning | Relevans för RUT |
| --- | --- | --- |
| [TWatchSK](https://github.com/JohnySeven/TWatchSK) | LilyGO T-Watch 2020 med ESP32, Wi-Fi och Signal K | Visar valbara båtvärden och Signal K-notiser på handleden. Närmast RUT:s klockidé. |
| [SC01 Plus Marine Instruments](https://github.com/mrstas/SC01_PLUS_MARINE_INSTRUMENTS) | Panlee SC01 Plus med ESP32, Signal K, SensESP och LVGL | Inspiration till större pekskärm med instrumentdata via Signal K. |
| [NMEA0183 MFD](https://github.com/Waps61/NMEA0183_mfd) | ESP32 med J1060P470-display och NMEA 0183 | Instrumentsidor för vind, kurs och färddata samt beräkning av TWS/TWA och MOB-funktion. |
| [Marine MFD ESP32](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040) | ESP32-S3 med 480 × 480-pekskärm och NMEA 2000 | Vind- och fartinstrument, svepnavigering, indikering av gamla data, watchdog och Raymarine-autopilotfunktioner. |
| [Autopilot ESP32 Wi-Fi](https://github.com/jeff-burright/Autopilot_ESP32_wifi) | ESP32 och LilyGO-klocka med ESP-NOW | Exempel på handledsbaserad manövrering av en segelbåtsautopilot. |
| [ESP32 NMEA2000 Multiprotocol Gateway](https://github.com/JaCharer/ESP32_NMEA2000_Multiprotocol_Gateway) | ESP32 med NMEA 2000/CAN och Wi-Fi | Exempel på gateway som förmedlar båtdata som Signal K och NMEA 0183 och visar en instrumentpanel i webbläsaren. |

Projekten använder olika kort, skärmar och protokoll. Kod behöver anpassas till RUT:s Waveshare ESP32-S3-Touch-AMOLED-2.06. Länkarna är referenser och innebär inte att projekten har integrerats eller testats med RUT. Kontrollera respektive projekts licens innan kod återanvänds.


## Media

[Demofilm](media/RUT_seglingsklockan_instagram_threads.mp4) och
[skärmillustration](media/seglingsklockans-tva-datasidor.png) är historiskt demomaterial från före AP-debug.
Simulatorns äldre Word-guide ligger kvar under docs/original eftersom den innehåller installationsinformation.
Aktuell klockfunktion och AP-protokoll beskrivs i guiderna ovan.
