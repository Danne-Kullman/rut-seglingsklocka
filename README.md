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

The watch shows state of charge, battery voltage and current, consumed amp-hours, solar power and daily yield. Tap a value for details. Readings expire after ten seconds. The hub uses IIXDR and the project-specific PRUTB and PRUTS sentences.

The USB simulator feeds the decoder after the BLE and decryption stages. Live Victron reception and onboard CAN still need verification. Simulated readings look like real readings on the watch. Keep `victron_config.h` and `wifi_config.h` private.

The [standalone AP test server](simulator/display4/ap_debug_server.py) supports separate testing. The display already provides this service on TCP 10111.
<!-- RUT-STATUS-END -->

<!-- RUT-CLI-BEGIN -->
## Build both devices with VS Code and Arduino CLI

Open the repository root in VS Code. Both ESP32-S3 targets use the Arduino framework. The same scripts run in the integrated terminal and in VS Code Tasks. PlatformIO and Arduino IDE are optional.

### Prepare your Mac

Install Python 3.9 or later and Arduino CLI. If the CLI is missing, run `brew install arduino-cli`. Check the installed tools and ESP32 core.

```bash
python3 --version
arduino-cli version
arduino-cli core list
```

The development Mac uses Arduino CLI 1.6.1 and Espressif ESP32 core 3.3.11. Keep an existing working core. On a new Mac with no ESP32 core, run the following once.

```bash
INDEX=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$INDEX"
arduino-cli core install esp32:esp32@3.3.11 --additional-urls "$INDEX"
```

### Configure the two targets

| Target | Sketch | Local library directory |
| --- | --- | --- |
| `watch` | [Sail-watch 1.4](firmware/Seglingsklocka_RUT_1-4/) | `~/Documents/Arduino/libraries` |
| `display4` | [Display 4 V4 0.7.3 DEBUG](firmware/RUT_Display_4/) | `~/Documents/Arduino_RUT_Display4/libraries` |

The runner sets `ARDUINO_DIRECTORIES_USER` separately for each build. Keep the two graphics library installations separate. The watch uses Arduino GFX 1.7.0 and Arduino DriveBus 1.0.1. The display uses the Waveshare V4 graphics library, WS_CH32_IO and NimBLE-Arduino 2.x. On a fresh machine, install or restore these libraries before compiling.

1. If `config/rut.local.json` is missing, copy `config/rut.example.json` to that path. Set the sketchbook roots, board profiles and serial ports for this Mac. The sketchbook root is the parent of the libraries directory.
2. Keep existing private headers. For each missing `wifi_config.h`, copy that sketch’s own `wifi_config.example.h` beside its `.ino` file and enter the Wi-Fi credentials. The two headers use different variable names.
3. For the display, copy `victron_config.example.h` to `victron_config.h` if missing. Leave both MAC addresses empty for USB simulation.
4. Keep local configuration, credentials and compiled binaries out of Git. Run `git status --short` before committing.

### Build and upload

Run **Tasks: Run Task** in VS Code and choose **RUT: Build All**, or press **Cmd+Shift+B** on macOS with the RUT tasks installed. The terminal equivalents are shown below.

```bash
bash scripts/rut.sh check
bash scripts/rut.sh devices
bash scripts/rut.sh build all
```

| Action | Watch | Display |
| --- | --- | --- |
| Build | `bash scripts/rut.sh build watch` | `bash scripts/rut.sh build display4` |
| Upload | `bash scripts/rut.sh upload watch` | `bash scripts/rut.sh upload display4` |
| Monitor at 115200 baud | `bash scripts/rut.sh monitor watch` | `bash scripts/rut.sh monitor display4` |
| Build output | `build/watch/` | `build/display4/` |

**Build All only compiles.** Upload rebuilds the selected target and prompts for its name. Both boards may appear as ESP32-S3 devices. Identify each port by unplugging one board at a time. Verify the flash size, partition scheme and OPI PSRAM settings against the working device profile before uploading. Close the monitor or simulator using that port first.

### Test the complete system

<!-- RUT-SIM-BEGIN -->
#### Run the Victron simulator in a separate terminal

Connect the watch and display to the same trusted Wi-Fi network. Only the display should advertise `rut.local`. Connect the display to the Mac over USB. For simulated energy data, leave both MAC addresses empty in the display's `victron_config.h` before building and uploading its firmware.

1. In VS Code, keep your development terminal open. Select **Terminal → New Terminal** for the simulator.
2. In the new terminal, switch to the repository root. Adjust the first line if you cloned the repository elsewhere.

```bash
cd "$HOME/Downloads/rut-seglingsklocka"
pwd
ls scripts/rut.sh
```

On the development Mac, `pwd` should print `/Users/daniel/Downloads/rut-seglingsklocka`. Check that `scripts/rut.sh` exists before continuing.

3. Start the simulator in this second terminal and leave it running.

```bash
bash scripts/rut.sh sim victron
```

The simulator sends a sailing route around Gotland, GPS position, speed, course, wind, depth and simulated BMV-712 Smart and SmartSolar MPPT readings over USB. The same terminal displays debug messages from the display, including simulated autopilot commands. For navigation alone, stop the simulator and run `bash scripts/rut.sh sim navigation`.

| VS Code terminal | Purpose | Command from the repository root |
| --- | --- | --- |
| 1 | Build both targets | `bash scripts/rut.sh build all` |
| 2 | Run the USB simulator | `bash scripts/rut.sh sim victron` |
| 3 (optional) | Monitor the watch | `bash scripts/rut.sh monitor watch` |

**Only one program can use the display's serial port at a time.** Close the display monitor before starting the simulator. Do not run `bash scripts/rut.sh monitor display4` while it is active. The watch monitor can run alongside the simulator on its own port.

To update the display, press **Ctrl+C** in terminal 2, run `bash scripts/rut.sh upload display4` in terminal 1, then restart the simulator in terminal 2. Stop the watch monitor before uploading to the watch. If USB ports change, run `bash scripts/rut.sh devices` and update `config/rut.local.json`.
<!-- RUT-SIM-END -->

#### Check the TCP connections

In terminal 1, check the NMEA stream with `nc -4 rut.local 10110`. Stop it with Ctrl+C, then query the simulated autopilot.

```bash
printf 'AP STATUS\n' | nc -4 -w 2 rut.local 10111
```

Expect a reply beginning with `OK STATUS`. The AP server logs commands and simulates state. CAN is listen-only. See the [display debug guide](docs/RUT_Display4_DEBUG.md) for message formats and diagnostics.
<!-- RUT-CLI-END -->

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
