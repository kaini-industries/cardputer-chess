#!/usr/bin/env python3
"""Capture 4x CardGFX frames on macOS using the host stubs and system ImageIO."""
import argparse
import configparser
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

TEST = Path(__file__).resolve().parent
ROOT = TEST.parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, nargs="?", default=ROOT / "audits/design/gallery")
    output = parser.parse_args().output.resolve()
    output.mkdir(parents=True, exist_ok=True)

    config = configparser.ConfigParser()
    config.read(ROOT / "platformio.ini")
    version = config["env:cardputer-adv"]["custom_firmware_version"]
    compiler = shlex.split(os.environ.get("CXX", "clang++"))
    # Same hardware boundaries as the regression suite, with a capture entry point.
    excluded = {"main.cpp", "nvs_blob_store.cpp", "esp_now_transport.cpp", "cardgfx_hal.cpp"}
    sources = [TEST / "scenes.cpp", TEST / "mocks.cpp"]
    for path in [ROOT / "src", ROOT / "lib/cardgfx/src"]:
        sources.extend(p for p in sorted(path.glob("*.cpp")) if p.name not in excluded)
    # Define the system Rect before the scene headers import CardGFX::Rect.
    flags = ["-std=c++17", "-include", "MacTypes.h", "-include", "cstdio", "-include", "cstring",
             "-DCARDGFX_GALLERY", "-DCARDGFX_USE_PSRAM=0", f'-DFIRMWARE_VERSION="{version}"',
             "-I", TEST / "stubs", "-I", "src", "-I", "lib/cardgfx/src",
             "-framework", "CoreFoundation", "-framework", "CoreGraphics", "-framework", "ImageIO"]
    with tempfile.TemporaryDirectory(prefix="cardputer-gallery-") as build:
        program = Path(build) / "capture"
        subprocess.run(compiler + flags + sources + ["-o", program], cwd=ROOT, check=True)
        subprocess.run([program], cwd=output, check=True)
    print(f"Saved CardGFX frames to {output}")


if __name__ == "__main__":
    main()
