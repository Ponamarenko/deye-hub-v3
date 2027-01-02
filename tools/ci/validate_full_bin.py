#!/usr/bin/env python3
"""Validate the merged full.bin image for Deye Hub v3 release (D11, D11.8.2, D11.8.3).

Checks:
  - factory slot size read from partitions.csv
  - app image fits in factory slot
  - full.bin flash size code = 16 MB (byte 3, bits 7-4 == 4)
  - all partitions fit within 16 MB flash
  - esptool image_info passes on full.bin, app.bin, bootloader.bin
"""
import csv
import subprocess
import sys
from pathlib import Path

FLASH_SIZE_BYTES = 16 * 1024 * 1024  # 16 MB per sdkconfig.defaults (N16R8)
FLASH_SIZE_CODE_16MB = 4  # byte 3 bits 7-4: 4 = 16 MB


def read_factory_slot_size(partitions_csv: Path) -> int:
    with open(partitions_csv, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = [p.strip() for p in line.split(",")]
            if len(parts) >= 5 and parts[0] == "factory":
                return int(parts[4], 16)
    return 0x300000  # fallback: 3 MB


def check_flash_size_code(full_bin: Path) -> int:
    data = full_bin.read_bytes()
    code = (data[3] >> 4) & 0xF
    return code


def check_partitions_fit(partitions_csv: Path) -> list[str]:
    bad = []
    with open(partitions_csv, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = [p.strip() for p in line.split(",")]
            if len(parts) < 5:
                continue
            name = parts[0]
            off = int(parts[3], 16)
            size = int(parts[4], 16)
            if off + size > FLASH_SIZE_BYTES:
                bad.append(f"{name}: 0x{off:X}+0x{size:X} > 0x{FLASH_SIZE_BYTES:X}")
    return bad


def run_image_info(image: Path) -> bool:
    try:
        result = subprocess.run(
            [sys.executable, "-m", "esptool", "--chip", "esp32s3", "image_info", str(image)],
            capture_output=True, text=True, check=True,
        )
        print(result.stdout)
        return True
    except subprocess.CalledProcessError as e:
        print(e.stdout)
        print(e.stderr)
        return False


def main() -> int:
    project = Path(".")
    partitions_csv = project / "partitions.csv"
    release_dir = project / "release"

    full_bin = release_dir / f"deye-hub-v3-full.bin"
    # Use the versioned name if present, otherwise fall back.
    versioned = list(release_dir.glob("deye-hub-v3-*-full.bin"))
    if versioned:
        full_bin = versioned[0]
    app_bin = release_dir / "app.bin"
    bootloader_bin = release_dir / "bootloader.bin"

    errors = []

    # 1. Factory slot size from partitions.csv
    slot_size = read_factory_slot_size(partitions_csv)
    print(f"factory slot size: {slot_size} bytes (0x{slot_size:X})")

    # 2. App image fits in factory slot
    app_size = app_bin.stat().st_size
    print(f"app image size: {app_size} bytes (0x{app_size:X})")
    if app_size > slot_size:
        errors.append(f"app image ({app_size}) exceeds factory slot ({slot_size})")
    else:
        print(f"app fits in factory slot: {slot_size - app_size} bytes free")

    # 3. Flash size code in full.bin header
    code = check_flash_size_code(full_bin)
    print(f"flash size code in full.bin header: {code} (4 = 16 MB)")
    if code != FLASH_SIZE_CODE_16MB:
        errors.append(
            f"full.bin flash size code {code} != 4 (expected 16 MB from sdkconfig)"
        )

    # 4. All partitions fit within 16 MB flash
    bad = check_partitions_fit(partitions_csv)
    if bad:
        errors.append("partitions exceed flash size:")
        for b in bad:
            errors.append(f"  {b}")
    else:
        print("all partitions fit within 16 MB flash")

    # 5. esptool image_info on bootable images
    for f in (full_bin, app_bin, bootloader_bin):
        print(f"=== esptool image_info {f} ===")
        if not run_image_info(f):
            errors.append(f"esptool image_info failed for {f}")

    if errors:
        print("\nERROR: validation failed:")
        for e in errors:
            print(f"  - {e}")
        return 1

    print("\nOK: full.bin validation passed (D11.8.2, D11.8.3)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
