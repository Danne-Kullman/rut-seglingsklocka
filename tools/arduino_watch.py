#!/usr/bin/env python3
"""Install the ESP32 core, build the watch, or use its USB serial port."""
import argparse
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from urllib.request import urlopen
from zipfile import BadZipFile, ZipFile

ROOT = Path(__file__).resolve().parents[1]
SKETCH = ROOT / "firmware" / "Seglingsklocka_RUT_1-3"
BUILD = ROOT / ".build"
LIBRARIES = ROOT / ".arduino-libraries"
DRIVEBUS_URL = (
    "https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/"
    "archive/refs/tags/v1.1.0.zip"
)
GFX_URL = (
    "https://downloads.arduino.cc/libraries/github.com/moononournation/"
    "GFX_Library_for_Arduino-1.6.9.zip"
)
DEPENDENCIES = (
    ("Arduino_DriveBus", "1.0.1", "Arduino_DriveBus_Library.h", DRIVEBUS_URL),
    ("GFX_Library_for_Arduino", "1.6.9", "Arduino_GFX_Library.h", GFX_URL),
)
CORE = "esp32:esp32@3.3.12"
INDEX = "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
FQBN = (
    "esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,PSRAM=opi,"
    "FlashSize=32M,PartitionScheme=app5M_fat24M_32MB"
)


def arduino(*args):
    subprocess.run(["arduino-cli", *map(str, args)], cwd=ROOT, check=True)


def install_library(folder, version, header, url):
    target = LIBRARIES / folder
    if (target / "src" / header).is_file():
        return
    print(f"Hämtar {folder} {version}", flush=True)
    with TemporaryDirectory(dir=LIBRARIES) as staging:
        staging = Path(staging)
        download = staging / "library.zip"
        with urlopen(url, timeout=60) as response, download.open("wb") as file:
            shutil.copyfileobj(response, file)
        with ZipFile(download) as archive:
            names = set(archive.namelist())
            roots = []
            for name in sorted(names):
                path = PurePosixPath(name)
                root = path.parent
                if path.name != "library.properties" or str(root / "src" / header) not in names:
                    continue
                properties = archive.read(name).decode("utf-8-sig").splitlines()
                if f"version={version}" in properties:
                    roots.append(root)
            if len(roots) != 1:
                raise ValueError(f"{folder} {version}: förväntade en biblioteksmapp i {url}")
            root = roots[0]
            prefix = f"{root}/"
            archive.extractall(staging, (name for name in names if name.startswith(prefix)))
        (staging / root).rename(target)


def build():
    library_args = []
    for folder, version, header, _ in DEPENDENCIES:
        library = LIBRARIES / folder
        if not (library / "src" / header).is_file():
            raise ValueError(f"{folder} {version} saknas. Kör tools/arduino_watch.py setup först.")
        library_args.extend(("--library", library))
    arduino("compile", "--fqbn", FQBN, *library_args, "--build-path", BUILD, SKETCH)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("setup", "build", "ports", "upload", "monitor"))
    parser.add_argument("--port", help="USB serial port, e.g. /dev/cu.usbmodem1101 or COM3")
    args = parser.parse_args()
    if args.action in {"upload", "monitor"} and not args.port:
        parser.error("--port krävs för upload och monitor")
    try:
        if args.action == "setup":
            arduino("core", "update-index", "--additional-urls", INDEX)
            arduino("core", "install", CORE, "--additional-urls", INDEX)
            LIBRARIES.mkdir(exist_ok=True)
            for dependency in DEPENDENCIES:
                install_library(*dependency)
        elif args.action == "build":
            build()
        elif args.action == "ports":
            arduino("board", "list")
        elif args.action == "upload":
            if not (SKETCH / "wifi_config.h").is_file():
                parser.error("Kopiera wifi_config.example.h till wifi_config.h och fyll i ditt Wi-Fi först.")
            build()
            arduino("upload", "--fqbn", FQBN, "--input-dir", BUILD, "--port", args.port, SKETCH)
        elif args.action == "monitor":
            arduino("monitor", "--port", args.port, "--config", "baudrate=115200")
    except (OSError, ValueError, BadZipFile) as error:
        print(f"FEL: {error}", file=sys.stderr)
        return 1
    except subprocess.CalledProcessError as error:
        return error.returncode
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
