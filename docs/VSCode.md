# RUT Sail-watch — VS Code on macOS

Open the repository root in VS Code. Use **Tasks: Run Task** and select **RUT: Build All**, or press Cmd+Shift+B. Existing tasks are retained. The installer backs up the old task file and ignore rules under ~/Library/Application Support/RUT/backups. It normalizes JSONC formatting and removes comments. Settings are unchanged.

Run from the repository root with Python 3.9+ and Arduino CLI.

```bash
bash scripts/rut.sh check
bash scripts/rut.sh devices
bash scripts/rut.sh build all
bash scripts/rut.sh build watch
bash scripts/rut.sh build display4
bash scripts/rut.sh upload watch
bash scripts/rut.sh upload display4
bash scripts/rut.sh monitor watch
bash scripts/rut.sh monitor display4
bash scripts/rut.sh sim navigation
bash scripts/rut.sh sim victron
```

Upload always rebuilds and asks you to verify the port. Both boards identify as ESP32-S3. Check ports by unplugging one board before the first upload. Stop simulators or serial monitors with Ctrl+C before using the same port. Watch and display monitors use 115200 baud. The simulator also displays USB debug messages.

Edit config/rut.local.json to change ports, library roots or board profiles. The display profile comes from a matching Arduino build cache if available. Otherwise the proposed display settings are ESP32-S3, 16 MB flash, OPI PSRAM, hardware USB CDC, CDC on boot disabled and Huge APP. Compare the partition scheme with your working Arduino IDE settings before uploading. Changing partitions may affect stored data. The watch uses its previously tested FQBN. No core upgrades are performed.

Each build uses its own ARDUINO_DIRECTORIES_USER and clean build output. Keep both local Arduino library folders. The full local sketchbooks, configuration headers and build products stay outside version control. Firmware binaries may contain credentials. Do not share them. No automated flashing, Git commits or pushes occur during setup.

## Test the complete system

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
