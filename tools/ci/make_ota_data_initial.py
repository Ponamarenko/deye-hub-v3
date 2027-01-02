#!/usr/bin/env python3
"""Generate ota_data_initial.bin which boots the main firmware from ota_0.

ESP-IDF's default ota_data_initial.bin is all 0xFF, so the bootloader falls
back to the `factory` partition. Our merged full.bin places the emergency
firmware in `factory` and the main firmware in `ota_0`, so otadata sector 0
must contain a valid esp_ota_select_entry_t selecting ota_0 (seq=1, VALID).

Format (ESP-IDF 5.3, esp_ota_select_entry_t, 32 bytes per 4096-byte sector):
  offset 0:  uint32 ota_seq   (slot = (ota_seq - 1) % ota_app_count)
  offset 24: uint32 ota_state (ESP_OTA_IMG_VALID = 2)
  offset 28: uint32 crc       (CRC32 of ota_seq, init 0xFFFFFFFF)
"""
import argparse
import binascii
import struct
import sys
from pathlib import Path

OTA_SECTOR_SIZE = 4096
OTA_DATA_SIZE = 2 * OTA_SECTOR_SIZE
ESP_OTA_IMG_VALID = 2
ESP_OTA_IMG_UNDEFINED = 0xFFFFFFFF


def read_ota_partition(partitions_csv: Path) -> tuple[int, int]:
    with open(partitions_csv, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = [p.strip() for p in line.split(",")]
            if len(parts) >= 5 and parts[0] == "otadata":
                return int(parts[3], 16), int(parts[4], 16)
    raise ValueError(f"otadata partition not found in {partitions_csv}")


def ota_select_crc(seq: int) -> int:
    return binascii.crc32(struct.pack("<I", seq), 0xFFFFFFFF) & 0xFFFFFFFF


def make_otadata(seq: int = 1, state: int = ESP_OTA_IMG_VALID) -> bytes:
    sector = bytearray([0xFF]) * OTA_SECTOR_SIZE
    struct.pack_into("<I", sector, 0, seq)
    struct.pack_into("<I", sector, 24, state)
    struct.pack_into("<I", sector, 28, ota_select_crc(seq))
    return bytes(sector) + bytes([0xFF]) * OTA_SECTOR_SIZE


def validate_otadata(data: bytes) -> tuple[int, int, int]:
    """Return (active_sector, seq, state) or raise ValueError."""
    if len(data) != OTA_DATA_SIZE:
        raise ValueError(f"unexpected otadata size {len(data)} (expected {OTA_DATA_SIZE})")
    entries = []
    for i in range(2):
        sector = data[i * OTA_SECTOR_SIZE:(i + 1) * OTA_SECTOR_SIZE]
        seq, state, crc = struct.unpack_from("<I", sector, 0)[0], \
                          struct.unpack_from("<I", sector, 24)[0], \
                          struct.unpack_from("<I", sector, 28)[0]
        valid = (seq != 0xFFFFFFFF and state not in (3, 4) and crc == ota_select_crc(seq))
        entries.append((valid, seq, state))
    valid_indices = [i for i, (valid, _, _) in enumerate(entries) if valid]
    if not valid_indices:
        raise ValueError("both otadata sectors invalid (bootloader would boot factory)")
    active = max(valid_indices, key=lambda i: entries[i][1])
    _, seq, state = entries[active]
    return active, seq, state


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--partitions", default="partitions.csv")
    parser.add_argument("--output", default="release/ota_data_initial.bin")
    args = parser.parse_args()

    offset, size = read_ota_partition(Path(args.partitions))
    if offset != 0xF000 or size != OTA_DATA_SIZE:
        raise SystemExit(f"unexpected otadata layout: 0x{offset:X}/0x{size:X} (expected 0xF000/0x2000)")

    data = make_otadata(seq=1, state=ESP_OTA_IMG_VALID)
    active, seq, state = validate_otadata(data)
    out = Path(args.output)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    print(f"ota_data_initial.bin: active sector {active}, seq={seq} -> ota_0, state=VALID (0x{state:X}), "
          f"crc=0x{ota_select_crc(seq):08X}, {len(data)} bytes -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
