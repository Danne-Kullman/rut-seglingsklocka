#!/usr/bin/env python3
"""Validate the RUT source export without installing services or ESP32 tools."""
import argparse
import ast
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SKETCH = ROOT / "firmware/Seglingsklocka_RUT_1-3"
SKETCH_NAMES = ("Seglingsklocka_RUT_1-3",)
SUPPORT = ("pin_config.h", "es8311.c", "es8311.h", "es8311_reg.h")
EXCLUDED = {".git", ".local", "__pycache__", ".idea", ".build", ".arduino-data", ".arduino-libraries", ".clangd", "build", "dist"}


def package_files():
    for path in sorted(ROOT.rglob("*")):
        relative = path.relative_to(ROOT)
        if relative.as_posix() == "README.md":
            continue
        if not path.is_file() or any(p in EXCLUDED for p in relative.parts):
            continue
        if ".vscode" in relative.parts and relative.as_posix() not in {
            ".vscode/settings.json", ".vscode/tasks.json",
        }:
            continue
        if path.name in {"wifi_config.h", "SHA256SUMS"} or path.name.startswith("~$") or ".log" in path.suffixes or path.name == ".DS_Store" or path.name.startswith("._"):
            continue
        if path.suffix in {".pyc", ".pyo", ".bin", ".elf", ".map"}:
            continue
        if path.name == ".env" or (path.name.startswith(".env.") and path.name != ".env.example"):
            continue
        yield path


def refresh_checksums():
    lines = [f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(ROOT).as_posix()}"
             for p in package_files()]
    (ROOT / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


def find_bash():
    candidates = [os.environ.get("RUT_BASH")]
    if os.name == "nt":
        for key in ("ProgramFiles", "ProgramFiles(x86)", "LocalAppData"):
            if root := os.environ.get(key):
                base = Path(root) / "Programs" if key == "LocalAppData" else Path(root)
                candidates.append(str(base / "Git" / "bin" / "bash.exe"))
    candidates.append(shutil.which("bash"))
    for candidate in filter(None, candidates):
        if os.name == "nt" and Path(candidate).parent.name.lower() in {"system32", "windowsapps"}:
            continue
        try:
            subprocess.run([candidate, "--version"], check=True, capture_output=True, timeout=10)
        except (OSError, subprocess.SubprocessError):
            continue
        return candidate
    raise ValueError("Bash saknas eller fungerar inte. Installera Git for Windows eller ange RUT_BASH.")


def run(require_board_support=False, sketch_name=SKETCH.name):
    sketch = ROOT / "firmware" / sketch_name
    manifest = ROOT / "SHA256SUMS"
    if not manifest.exists():
        raise ValueError("SHA256SUMS saknas")
    listed = set()
    for line in manifest.read_text(encoding="utf-8").splitlines():
        digest, name = line.split("  ", 1)
        path = ROOT / name
        if path.resolve().is_relative_to(ROOT) is False:
            raise ValueError("Ogiltig sokvag i SHA256SUMS")
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Kontrollsumma stammer inte: {name}")
        listed.add(name)
    actual = {p.relative_to(ROOT).as_posix() for p in package_files()}
    if listed != actual:
        raise ValueError(f"Fillistan har andrats; kor --refresh-checksums. Nya: {actual-listed}; borttagna: {listed-actual}")
    print(f"OK: SHA256 for {len(listed)} filer")

    source = json.loads((ROOT / "SOURCES.json").read_text(encoding="utf-8"))
    for entry in source["source_files"]:
        if entry.get("content") == "unchanged":
            current = hashlib.sha256((ROOT / entry["path"]).read_bytes()).hexdigest()
            if current != entry["sha256"]:
                raise ValueError(f"Originalfil har andrats: {entry['path']}")
    print("OK: originalfiler matchar exporterade kallor")

    for path in package_files():
        if path.suffix == ".py":
            ast.parse(path.read_text(encoding="utf-8"), filename=str(path))
        elif path.suffix == ".json":
            json.loads(path.read_text(encoding="utf-8"))
    print("OK: Python-syntax och JSON")

    installer = ROOT / "simulator/install/install-rut-gotland.sh"
    embedded = installer.read_text(encoding="utf-8").split("<<'GOTLAND_PY'\n", 1)[1].split("\nGOTLAND_PY\n", 1)[0] + "\n"
    if embedded != (ROOT / "simulator/gotland.py").read_text(encoding="utf-8"):
        raise ValueError("gotland.py skiljer sig fran installationsskriptets Python-block")
    print("OK: fristaende och inbaddad simulator ar identiska")

    preview = subprocess.run([sys.executable, str(ROOT / "simulator/gotland.py"), "--preview"],
                             check=True, capture_output=True, text=True, timeout=10).stdout
    sentences = preview.splitlines()
    if len(sentences) != 10:
        raise ValueError(f"Forvantade 10 NMEA-meningar, fick {len(sentences)}")
    for sentence in sentences:
        if not sentence.startswith("$"):
            raise ValueError("Ogiltig NMEA-start")
        body, checksum = sentence[1:].rsplit("*", 1)
        expected = 0
        for char in body:
            expected ^= ord(char)
        if len(checksum) != 2 or int(checksum, 16) != expected:
            raise ValueError("Ogiltig NMEA-kontrollsumma")
    kinds = {line[3:6] for line in sentences}
    if not {"RMC", "GGA", "VTG", "HDT", "VHW", "MWV", "MWD", "DPT", "MTW"}.issubset(kinds):
        raise ValueError("NMEA-meningar saknas")
    print("OK: NMEA-preview och 10 kontrollsummor")

    bash = find_bash()
    for path in sorted((ROOT / "simulator/install").glob("*.sh")):
        subprocess.run([bash, "-n", path.relative_to(ROOT).as_posix()], cwd=ROOT, check=True)
    print("OK: Bash-syntax; installationsskripten har inte korts")

    ino = sketch / (sketch.name + ".ino")
    if not ino.is_file():
        raise ValueError("Arduino-mappens namn och huvudfilens namn matchar inte")
    required = SUPPORT if '#include "pin_config.h"' in ino.read_text(encoding="utf-8") else SUPPORT[1:]
    required += ("ap_client.h", "wifi_config.example.h")
    for name in SKETCH_NAMES:
        if not (ROOT / "firmware" / name / (name + ".ino")).is_file():
            raise ValueError(f"Huvudfil saknas: {name}")
    missing = [name for name in required if not (sketch / name).is_file()]
    if missing:
        message = "Kortstod saknas: " + ", ".join(missing)
        if require_board_support:
            raise ValueError(message)
        print("INFO: " + message)
        print("INFO: Se docs/FIRMWARE.md. ESP32-firmware har inte kompilerats.")
    else:
        print(f"OK: {len(required)} stodfiler finns for {sketch.name}. ESP32-kompilering kors separat.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--require-board-support", action="store_true")
    parser.add_argument("--sketch", choices=SKETCH_NAMES, default=SKETCH.name)
    parser.add_argument("--refresh-checksums", action="store_true")
    args = parser.parse_args()
    try:
        if args.refresh_checksums:
            refresh_checksums()
            print("Uppdaterade SHA256SUMS")
        run(args.require_board_support, args.sketch)
    except (ValueError, OSError, SyntaxError, KeyError, subprocess.SubprocessError) as exc:
        print(f"FEL: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
