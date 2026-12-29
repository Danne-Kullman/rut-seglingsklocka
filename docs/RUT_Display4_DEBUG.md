# RUT Display 4 V4 · 0.7.3 DEBUG

Open `firmware/RUT_Display_4/RUT_Display_4.ino` in Arduino IDE. Select ESP32S3 Dev Module with OPI PSRAM. Use the Waveshare V4 libraries including Arduino GFX and WS_CH32_IO, plus NimBLE-Arduino 2.x by h2zero. Copy the Wi-Fi and Victron example headers to `wifi_config.h` and `victron_config.h` in the sketch directory. Enter your Wi-Fi credentials and upload.

## USB simulation

Leave both Victron MAC addresses empty. Close Serial Monitor and run this from the repository root.

```bash
python3 simulator/display4/rut_usb.py --victron
```

Append the display port if necessary. Press Ctrl+C to stop. Omit `--victron` for navigation only. Two checksummed PRUTV records feed the energy decoder directly, bypassing BLE reception and decryption. TCP clients receive simulated readings in the same format as real data. Use a separate trusted test network.

## Victron devices

Enable Instant Readout in VictronConnect. Find the encryption data in each device’s product information. Enter each MAC address in AA:BB:CC:DD:EE:FF format and its 32-digit hexadecimal key without spaces in the local Victron header. Upload again. Entering either MAC disables both simulated energy sources. Never commit credentials. Git ignore rules do not protect files already tracked.

The passive scanner supports one BMV-712 Smart and one SmartSolar controller. Compare readings against VictronConnect. BLE OK means the receiver decoded a record. It does not authenticate the sender.

## Diagnostics

Open STATUS → VICTRON → BLE DEBUG. Tap the debug screen to return. On the energy page, tap the bottom for diagnostics or elsewhere for status. Values expire after ten seconds. In simulation mode OK counts decoded USB records and BLE RX counts real advertisements.

LISTEN indicates an open TCP listener. Port 10110 shows active clients. Port 10111 counts accepted connections since startup, including status requests and port tests. USB DEBUG shows recent events. The simulator prints the serial log. Alternatively, stop the simulator and use Serial Monitor at 115200 baud.

## NMEA 0183 output on TCP 10110

- IIXDR uses BATVOLT000 and BATCURR000 for the BMV. BATTEMP000 requires an auxiliary temperature sensor. The 001 suffix identifies the SmartSolar output, even when both devices monitor the same battery.
- PRUTB carries charge percentage, consumed amp-hours as a negative value and remaining minutes.
- PRUTS carries solar power in watts and daily energy in kWh.

Empty fields indicate missing values. PRUTB and PRUTS require a compatible parser. CAN runs in listen-only mode at 250 kbit/s.

## Autopilot debug on TCP 10111

The TCP ports have no access control. Any reachable client can change the simulated state. No commands reach the physical pilot or CAN bus. Restarting or changing IP resets the simulation to standby and compass mode.

```bash
printf 'AP_DEBUG COURSE +1\n' | nc -w 2 rut.local 10111
printf 'AP STATUS\n' | nc -w 2 rut.local 10111
```

Send one LF or CRLF terminated line per connection. AP_DEBUG STATUS is also valid. Replies include OK LOGGED or OK STATUS with ON=0 for standby, ON=1 for auto, MODE=0 for compass and MODE=1 for wind. Errors include ERR NOT_LIVE, ERR SYNTAX and ERR UNKNOWN. Course changes and tacks are logged only. No log files are stored on the display.
