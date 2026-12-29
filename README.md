# RUT Sail-watch

<!-- RUT-STATUS-BEGIN -->
## Project status · 29 December 2026

![RUT debug setup showing USB and TCP traffic between the Mac, display and watch](docs/RUT-debug.svg)

| Component | Version | Features |
| --- | --- | --- |
| [Sailing watch](firmware/Seglingsklocka_RUT_1-4/) | 1.4 | Race, cruise, battery, autopilot controls, mode selection and diagnostics |
| [RUT Display 4 V4](firmware/RUT_Display_4/) | 0.7.3 DEBUG | USB input, Wi-Fi, mDNS, NMEA server, Victron BLE receiver and passive CAN monitoring |
| [USB simulator](simulator/display4/rut_usb.py) | macOS | Gotland sailing route and optional simulated battery and solar data |

**Autopilot commands are simulated.** The watch uses `AP_LIVE=false`. The display logs commands over USB and returns simulated status to the watch. It sends no commands to CAN, SeaTalkng or a physical autopilot.

### Run a local test

1. Copy each sketch’s `wifi_config.example.h` to `wifi_config.h`. Connect both devices to the same trusted Wi-Fi network. Reserve `rut.local` for the display.
2. Build the watch in VS Code with Arduino CLI and the display in Arduino IDE. See the [display setup guide](docs/RUT_Display4_DEBUG.md).
3. Close the display’s serial monitor. Run `python3 simulator/display4/rut_usb.py --victron`. Append the display’s serial port if multiple USB devices are connected.
4. Run `nc rut.local 10110` to inspect NMEA 0183 data. Press Ctrl+C to stop. Run `printf 'AP STATUS\n' | nc -w 2 rut.local 10111` to check the simulated autopilot state.

The watch shows state of charge, battery voltage and current, consumed amp-hours, solar power and daily yield. Tap a value for details. Readings expire after ten seconds. The hub uses IIXDR and the project-specific PRUTB and PRUTS sentences.

The USB simulator feeds the decoder after the BLE and decryption stages. Live Victron reception and onboard CAN still need verification. Simulated readings look like real readings on the watch. Keep `victron_config.h` and `wifi_config.h` private.

The [standalone AP test server](simulator/display4/ap_debug_server.py) supports separate testing. The display already provides this service on TCP 10111.
<!-- RUT-STATUS-END -->

RUT 1-3 displays NMEA 0183 instrument data on a Waveshare ESP32-S3-Touch-AMOLED-2.06.
The Gotland simulator generates data on Raspberry Pi for testing with Signal K and the clock.

The project was created based on an idea from another project, but when I finally had the hardware, I started from scratch. My plan is to build a different clock with better durability and water protection, as well as building an ESP32-based gateway between NMEA2000 and WiFi.

Planned new hardware:

https://lilygo.cc/products/t-watch-ultra?srsltid=AY6E960iwPtgytISI6SbFjLYFJAgJlK39qlkSznXJBmCc-RnIrnxRZOP&_su_rec=0Lq6txJWWycFM4LugkEYlG8bMBGgKhjH9zecR2WPl1uvL3HRuFYGgfBa-4odrNwNO-KHP-Ox-9xxznmboXDZVk4A9R0IiCq4107aCocnSv9Ccfp_v7XGRqHBdwB6Z7MIGMc0mQGJifV_jHbXlFGEkmFo6G-1cnuHNRdp_UBuopYDxYlIpYfOYc2nDWecfADXPdB84qQxujz7VaJcL_R-oeYLPioJ7sliZhnLILZzmH1YrQHtyIW5raYtiCev7NQgjn1NQ3_SS4Nz6GC4TouEaXRU1QjjZaR10e0Lio6Ws29WYjRyxp4-kZnVYlvGbWRIXljARA&_su_rec_id=83b41749-e0ee-4ee7-be65-c0128f46bd59-1797010977

Display and gateway
https://www.waveshare.com/esp32-s3-touch-lcd-4.htm?srsltid=AY6E961T7YR_lepFYTjnnboUBNUTa4LKqh_uwr2WQQHsFDMZszDDMkT_

Next steps:
Bug fixes.
Firmware for gateway that fetches NMEA2000 from bus to WiFi.
BLE connection from Victron devices as NMEA data on WiFi and NMEA2000.


## Getting Started

1. Open `Seglingsklocka_RUT_1-3.code-workspace` in VS Code or follow the [Arduino IDE guide](docs/FIRMWARE.md).
2. Copy the Wi-Fi template in the sketch folder to `wifi_config.h` and configure your network.
3. Build with ESP32 3.3.12 and upload via USB according to the [firmware guide](docs/FIRMWARE.md).
4. Follow the [simulator guide](docs/SIMULATOR.md) for Raspberry Pi or run `python3 simulator/gotland.py --preview` for local NMEA testing.
5. Start if needed `python3 scripts/ap_debug_server.py` on the Pi for [AP simulation](docs/AUTOPILOT_DEBUG.md).

## Clock Views

| Mode | Content |
| --- | --- |
| RACE | STW, COG, AWA, AWS, TWA and TWS |
| CRUISE | SOG, COG, TWS, TWA, depth and water temperature |
| AP | COG and test buttons for course change and stroke |
| AP AV/PA | Simulated AUTO/STANDBY and COURSE/WIND |
| STATUS/DEBUG | Network, connection, power selection and events |
| Clock Mode | Date/time with Wi-Fi disabled |

Short BOOT press changes mode and can silence an active alarm. Hold BOOT for about
two seconds for clock mode. Short PWR press toggles brightness. Press an instrument
field to enlarge it.

## Connections

| Function | Transport |
| --- | --- |
| Instruments to clock | `rut.local:10110` via TCP |
| AP-debug from clock | `rut.local:10111` via TCP |
| Simulator to Signal K | UDP 10111 |
| Signal K web | http://rut.local:3000 |
| Simulator map | http://rut.local:8088 |
| NTP example | UDP 123 on 192.168.50.1 |

## Verification and Publishing

```bash
python3 tools/check_package.py --require-board-support
python3 -m unittest discover -s tests -v
```

GitHub Actions runs package controls, TCP tests and a separate ESP32 build.
See the [verification plan](docs/VERIFIERING.md) for installation and hardware testing.
Build tools, ESP32 core, Arduino libraries and Signal K are installed according to the guides.
The package contains the project source code and simulator installation scripts.

- [Publish on GitHub](docs/GITHUB.md)
- [Demonstrate the project](docs/DEMO.md)
- [Install Arduino libraries](docs/FIRMWARE.md#arduino-ide)

## Related Projects and Inspiration


The following independent GitHub projects are relevant for continued development of RUT's tacking clock, instrument displays and connection to the boat's network.

| Project | Platform and Connection | Relevance for RUT |
| --- | --- | --- |
| [TWatchSK](https://github.com/JohnySeven/TWatchSK) | LilyGO T-Watch 2020 with ESP32, Wi-Fi and Signal K | Displays selectable boat values and Signal K notifications on the wristband. Closest to RUT's clock idea. |
| [SC01 Plus Marine Instruments](https://github.com/mrstas/SC01_PLUS_MARINE_INSTRUMENTS) | Panlee SC01 Plus with ESP32, Signal K, SensESP and LVGL | Inspiration for larger touchscreen with instrument data via Signal K. |
| [NMEA0183 MFD](https://github.com/Waps61/NMEA0183_mfd) | ESP32 with J1060P470 display and NMEA 0183 | Instrument pages for wind, course and travel data plus calculation of TWS/TWA and MOB function. |
| [Marine MFD ESP32](https://github.com/HugoJunkers/Marine-MFD-ESP32-4848S040) | ESP32-S3 with 480 × 480 touchscreen and NMEA 2000 | Wind and speed instruments, sweep navigation, indication of old data, watchdog and Raymarine autopilot functions. |
| [Autopilot ESP32 Wi-Fi](https://github.com/jeff-burright/Autopilot_ESP32_wifi) | ESP32 and LilyGO clock with ESP-NOW | Example of wristband-based control of a sailboat's autopilot. |
| [ESP32 NMEA2000 Multiprotocol Gateway](https://github.com/JaCharer/ESP32_NMEA2000_Multiprotocol_Gateway) | ESP32 with NMEA 2000/CAN and Wi-Fi | Example of gateway that mediates boat data as Signal K and NMEA 0183 and displays an instrument panel in the web browser. |

The projects use different boards, screens and protocols. Code needs to be adapted for RUT's Waveshare ESP32-S3-Touch-AMOLED-2.06. Links are references and do not mean the projects have been integrated or tested with RUT. Check each project's license before code is reused.


## Media

[Demo film](media/RUT_seglingsklockan_instagram_threads.mp4) and
[screenshot illustration](media/seglingsklockans-tva-datasidor.png) are historical demo material from before AP-debug.
The simulator's older Word guide remains under docs/original as it contains installation information.
Current clock function and AP protocol are described in the guides above.
