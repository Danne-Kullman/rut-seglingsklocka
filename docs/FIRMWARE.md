# Bygg och ladda upp RUT 1-3

Klockan är Waveshare ESP32-S3-Touch-AMOLED-2.06. Öppna
[Seglingsklocka_RUT_1-3.ino](../firmware/Seglingsklocka_RUT_1-3/Seglingsklocka_RUT_1-3.ino)
i Arduino IDE eller arbetsytan `Seglingsklocka_RUT_1-3.code-workspace` i VS Code.

Kopiera `wifi_config.example.h` till `wifi_config.h` i sketchmappen och fyll i ditt
Wi-Fi. Filen är lokal och ignoreras av Git. Byggkontrollen kan använda mallen direkt.
Om Signal K körs som `rut.local`, behåll `nmeaHost = "rut"` och port `10110`.

## VS Code eller terminal

Installera Python 3.10+ och [Arduino CLI](https://arduino.github.io/arduino-cli/latest/installation/).
Kontrollera att `arduino-cli version` fungerar i en ny terminal. Kör från projektroten:

```bash
python3 tools/arduino_watch.py setup
python3 tools/arduino_watch.py build
python3 tools/arduino_watch.py ports
python3 tools/arduino_watch.py upload --port /dev/cu.usbmodem1101
python3 tools/arduino_watch.py monitor --port /dev/cu.usbmodem1101
```

Byt porten mot värdet från `ports`. I Windows kör du `py -3` i stället för
`python3` och använder en port som `COM3`. I VS Code finns motsvarande uppgifter
under **Tasks → Run Task**. **RUT 1-3: Bygg** är standardåtgärden för byggning.
`setup` installerar ESP32-kärnan och hämtar båda Arduino-biblioteken. Biblioteken
sparas lokalt i `.arduino-libraries/`, som Git ignorerar. Samma `setup` körs i
GitHub Actions. I VS Code heter uppgiften **RUT 1-3: Installera ESP32 och Arduino-bibliotek**.

## Arduino IDE

Installera **esp32 by Espressif Systems 3.3.12** via Boards Manager. Om paketet
saknas i listan, lägg till denna URL under **Additional Boards Manager URLs**:

```text
https://espressif.github.io/arduino-esp32/package_esp32_index.json
```

Installera följande två bibliotek:

| Bibliotek | Version | Installation |
| --- | --- | --- |
| Arduino_DriveBus | 1.0.1 | Packa upp [Waveshares källkods-ZIP v1.1.0](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/archive/refs/tags/v1.1.0.zip). Kopiera mappen `examples/arduino/libraries/Arduino_DriveBus` till `libraries` i din sketchbook. |
| GFX Library for Arduino | 1.6.9 | Sök efter **GFX Library for Arduino** av Moon On Our Nation i **Library Manager** och välj version **1.6.9**. Du kan också hämta [Arduino-bibliotekets ZIP](https://downloads.arduino.cc/libraries/github.com/moononournation/GFX_Library_for_Arduino-1.6.9.zip) och välja **Sketch → Include Library → Add .ZIP Library**. |

I Arduino IDE:s **Settings/Preferences** visas sökvägen under **Sketchbook location**.
Kontrollera att `Arduino_DriveBus` ligger direkt under `libraries` och att
`library.properties` och `src` finns i biblioteksmappen. Starta om Arduino IDE.
ES8311-drivrutinen och AP-headern ligger bredvid huvudsketchen.

| Inställning | Värde från den medföljande 1-3-arbetsytan |
| --- | --- |
| Board | ESP32S3 Dev Module |
| USB Mode | Hardware CDC and JTAG |
| USB CDC On Boot | Disabled |
| PSRAM | OPI PSRAM |
| Flash Size | 32 MB |
| Partition Scheme | `app5M_fat24M_32MB` |

Välj rätt USB-port och kör **Verify** följt av **Upload**. Kompilering med
projektets inställningar finns som ett eget jobb i GitHub Actions.
