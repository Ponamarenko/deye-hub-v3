#!/usr/bin/env python3
"""Generate core/generated/registers_gen.h from registers/registers.csv.

Output: a plain C++17 header with a static array of register descriptors
(const char* strings, fixed-size types). No dynamic memory, no ESP-IDF deps.
"""

import csv
import sys
from pathlib import Path

HEADER = """// Generated from registers/registers.csv by tools/gen_registers.py
// DO NOT EDIT BY HAND.
#pragma once

#include <cstddef>
#include <cstdint>

namespace deye::registers {

enum class RegType : uint8_t { kU16, kS16, kU32LE, kU32BE, kU64LE, kU64BE, kASCII };
enum class RegAccess : uint8_t { kReadOnly, kReadWrite };
enum class Confidence : uint8_t { kConfirmed, kAppMap, kUnknown };

struct RegDescriptor {
  uint16_t address;
  const char* name;
  RegType type;
  uint16_t count;
  double scale;
  const char* unit;
  RegAccess access;
  const char* profile;
  const char* source;
  Confidence confidence;
  const char* notes;
};

inline constexpr RegDescriptor kRegisters[] = {
"""

FOOTER = """};

inline constexpr size_t kRegisterCount = sizeof(kRegisters) / sizeof(kRegisters[0]);

inline const RegDescriptor* find(uint16_t address, const char* profile = "lp1") {
  for (size_t i = 0; i < kRegisterCount; ++i) {
    const bool profile_match = (profile == nullptr) || (kRegisters[i].profile[0] == profile[0] && kRegisters[i].profile[1] == profile[1]);
    if (kRegisters[i].address == address && profile_match) return &kRegisters[i];
  }
  return nullptr;
}

}  // namespace deye::registers
"""

TYPE_MAP = {
    "u16": "RegType::kU16",
    "s16": "RegType::kS16",
    "u32le": "RegType::kU32LE",
    "u32be": "RegType::kU32BE",
    "u64le": "RegType::kU64LE",
    "u64be": "RegType::kU64BE",
    "ascii": "RegType::kASCII",
}
ACCESS_MAP = {"ro": "RegAccess::kReadOnly", "rw": "RegAccess::kReadWrite"}
CONF_MAP = {
    "confirmed": "Confidence::kConfirmed",
    "app-map": "Confidence::kAppMap",
    "unknown": "Confidence::kUnknown",
}


def c_string(s: str) -> str:
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def parse_scale(value: str):
    value = value.strip()
    if value == "raw":
        return "0.0"  # sentinel: raw means no scale applied
    try:
        float(value)
        return value
    except ValueError:
        raise SystemExit(f"ERROR: invalid scale '{value}' (heuristic names are not allowed)")


def load_rows(csv_path: Path):
    rows = []
    with csv_path.open(newline="", encoding="utf-8") as fh:
        for lineno, row in enumerate(csv.reader(fh), start=1):
            if not row or row[0].strip().startswith("#") or all(not c.strip() for c in row):
                continue
            if row[0] == "profile":
                continue
            if len(row) != 11:
                raise SystemExit(f"ERROR: {csv_path}:{lineno}: expected 11 fields, got {len(row)}")
            profile, addr_str, name, rtype, count, scale, unit, access, source, confidence, notes = row
            try:
                address = int(addr_str, 0)
            except ValueError:
                raise SystemExit(f"ERROR: {csv_path}:{lineno}: invalid address '{addr_str}'")
            if rtype not in TYPE_MAP:
                raise SystemExit(f"ERROR: {csv_path}:{lineno}: unknown type '{rtype}'")
            try:
                count_i = int(count)
            except ValueError:
                raise SystemExit(f"ERROR: {csv_path}:{lineno}: invalid count '{count}'")
            if access not in ACCESS_MAP:
                raise SystemExit(f"ERROR: {csv_path}:{lineno}: unknown access '{access}'")
            if confidence not in CONF_MAP:
                raise SystemExit(f"ERROR: {csv_path}:{lineno}: unknown confidence '{confidence}'")
            rows.append((address, name, rtype, count_i, scale, unit, access,
                         profile, source, confidence, notes))
    return rows


def main() -> int:
    root = Path(__file__).resolve().parent.parent
    csv_path = root / "registers" / "registers.csv"
    out_path = root / "core" / "generated" / "registers_gen.h"
    rows = load_rows(csv_path)

    # Safety: one address per profile.
    seen = set()
    for (address, name, _rtype, _count, _scale, _unit, _access, profile, _source, _conf, _notes) in rows:
        key = (profile, address)
        if key in seen:
            raise SystemExit(f"ERROR: duplicate register {profile} 0x{address:04X} ({name})")
        seen.add(key)

    lines = [HEADER]
    for (address, name, rtype, count_i, scale, unit, access,
         profile, source, confidence, notes) in rows:
        lines.append(
            f"  {{0x{address:04X}, {c_string(name)}, {TYPE_MAP[rtype]}, "
            f"{count_i}, {parse_scale(scale)}, {c_string(unit)}, "
            f"{ACCESS_MAP[access]}, {c_string(profile)}, {c_string(source)}, "
            f"{CONF_MAP[confidence]}, {c_string(notes)}}},"
        )
    lines.append(FOOTER)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Generated {out_path} with {len(rows)} registers from {csv_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
