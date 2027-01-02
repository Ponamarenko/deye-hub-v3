#!/usr/bin/env python3
"""Validate the merged full.bin image for Deye Hub v3 release (D11, Wave 1).

Checks:
  - partition offsets/sizes from partitions.csv (factory, ota_0, otadata)
  - app image fits in ota_0, emergency image fits in factory
  - full.bin flash size code = 16 MB (byte 3, bits 7-4 == 4)
  - all partitions fit within 16 MB flash
  - bootloader at 0x0, partition table at 0x8000 (aa 50)
  - otadata at otadata.offset selects ota_0 (seq=1, VALID, valid CRC, sector 1 erased)
  - app.bin and emergency.bin are embedded at their exact partition offsets
  - esptool image_info passes on full.bin, app.bin, emergency.bin, bootloader.bin
  - espsecure verify_signature --version 2 passes on app.bin and emergency.bin
"""
import os
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from make_ota_data_initial import validate_otadata  # noqa: E402

FLASH_SIZE_BYTES = 16 * 1024 * 1024  # 16 MB per sdkconfig.defaults (N16R8)
FLASH_SIZE_CODE_16MB = 4  # byte 3 bits 7-4: 4 = 16 MB


def read_partitions(partitions_csv: Path) -> dict[str, tuple[int, int]]:
    result = {}
    with open(partitions_csv, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = [p.strip() for p in line.split(",")]
            if len(parts) >= 5:
                result[parts[0]] = (int(parts[3], 16), int(parts[4], 16))
    return result


def run_tool(module: str, args: list[str]) -> bool:
    try:
        result = subprocess.run(
            [sys.executable, "-m", module] + args,
            capture_output=True, text=True, check=True,
        )
        print(result.stdout.strip())
        return True
    except subprocess.CalledProcessError as e:
        print(e.stdout)
        print(e.stderr)
        return False


def main() -> int:
    project = Path(".")
    partitions_csv = project / "partitions.csv"
    release_dir = project / "release"

    versioned = list(release_dir.glob("deye-hub-v3-*-full.bin"))
    full_bin = versioned[0] if versioned else release_dir / "deye-hub-v3-full.bin"
    app_bin = release_dir / "app.bin"
    emergency_bin = release_dir / "emergency.bin"
    bootloader_bin = release_dir / "bootloader.bin"
    ota_data_initial = release_dir / "ota_data_initial.bin"

    errors = []
    parts = read_partitions(partitions_csv)
    print(f"partitions from {partitions_csv}: {len(parts)} entries")

    # 1. Required layout from partitions.csv (never hardcoded)
    for name in ("otadata", "factory", "ota_0", "ota_1"):
        if name not in parts:
            errors.append(f"missing partition '{name}' in {partitions_csv}")
    if errors:
        print("\nERROR: validation failed:")
        for e in errors:
            print(f"  - {e}")
        return 1

    otadata_off, otadata_size = parts["otadata"]
    factory_off, factory_size = parts["factory"]
    ota0_off, ota0_size = parts["ota_0"]

    # 2. Images fit their slots
    app_size = app_bin.stat().st_size
    emergency_size = emergency_bin.stat().st_size
    print(f"app image: {app_size} bytes (0x{app_size:X}) in ota_0 (0x{ota0_size:X})")
    print(f"emergency image: {emergency_size} bytes (0x{emergency_size:X}) in factory (0x{factory_size:X})")
    if app_size > ota0_size:
        errors.append(f"app image ({app_size}) exceeds ota_0 slot ({ota0_size})")
    if emergency_size > factory_size:
        errors.append(f"emergency image ({emergency_size}) exceeds factory slot ({factory_size})")

    data = full_bin.read_bytes()

    # 3. Flash size code in full.bin header
    code = (data[3] >> 4) & 0xF
    print(f"flash size code in full.bin header: {code} (4 = 16 MB)")
    if code != FLASH_SIZE_CODE_16MB:
        errors.append(f"full.bin flash size code {code} != 4 (expected 16 MB from sdkconfig)")

    # 4. All partitions fit within 16 MB flash
    for name, (off, size) in parts.items():
        if off + size > FLASH_SIZE_BYTES:
            errors.append(f"{name}: 0x{off:X}+0x{size:X} > 0x{FLASH_SIZE_BYTES:X}")

    # 5. Bootloader + partition table at fixed addresses
    if data[0] != 0xE9:  # ESP_IMAGE_HEADER_MAGIC
        errors.append("bootloader magic 0xE9 missing at 0x0 in full.bin")
    if data[0x8000:0x8002] != b"\xaa\x50":
        errors.append("partition table magic aa50 missing at 0x8000 in full.bin")

    # 6. otadata selects ota_0 (Wave 1 item 1)
    otadata = data[otadata_off:otadata_off + otadata_size]
    try:
        active, seq, state = validate_otadata(otadata)
        ota_app_count = len([k for k in parts if k.startswith("ota_")])
        slot = (seq - 1) % ota_app_count
        print(f"otadata @0x{otadata_off:X}: sector={active}, seq={seq} -> ota_{slot}, state={state}")
        if slot != 0:
            errors.append(f"otadata selects ota_{slot}, expected ota_0")
        if state != 2:  # ESP_OTA_IMG_VALID
            errors.append(f"otadata state={state}, expected ESP_OTA_IMG_VALID (2)")
        if active != 0:
            errors.append(f"active otadata sector={active}, expected 0 (sector 1 must stay erased)")
        inactive = otadata[(active ^ 1) * 4096:((active ^ 1) + 1) * 4096]
        if inactive != b"\xff" * 4096:
            errors.append("inactive otadata sector is not erased")
        if ota_data_initial.exists() and ota_data_initial.read_bytes() != otadata:
            errors.append("release/ota_data_initial.bin differs from otadata embedded in full.bin")
    except ValueError as e:
        errors.append(f"invalid otadata: {e}")

    # 7. Exact images embedded at partition offsets
    if data[ota0_off:ota0_off + app_size] != app_bin.read_bytes():
        errors.append(f"app.bin not embedded at ota_0 (0x{ota0_off:X})")
    if data[factory_off:factory_off + emergency_size] != emergency_bin.read_bytes():
        errors.append(f"emergency.bin not embedded at factory (0x{factory_off:X})")

    # 8. esptool image_info on bootable images
    for f in (full_bin, app_bin, emergency_bin, bootloader_bin):
        print(f"=== esptool image_info {f.name} ===")
        if not run_tool("esptool", ["--chip", "esp32s3", "image_info", str(f)]):
            errors.append(f"esptool image_info failed for {f}")

    # 9. ESP-IDF app signature verification (no Secure Boot / no eFuses)
    signing_key = os.environ.get("OTA_SIGNING_KEY")
    if not signing_key or not Path(signing_key).is_file():
        errors.append("OTA_SIGNING_KEY must point to the ephemeral RSA-3072 v2 signing key")
    else:
        for f in (app_bin, emergency_bin):
            print(f"=== espsecure verify_signature {f.name} ===")
            if not run_tool("espsecure", ["verify_signature", "--version", "2",
                                          "--keyfile", signing_key, str(f)]):
                errors.append(f"espsecure signature verification failed for {f}")

    if errors:
        print("\nERROR: validation failed:")
        for e in errors:
            print(f"  - {e}")
        return 1

    print("\nOK: full.bin validation passed (D11, otadata->ota_0, signed apps)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
