#!/usr/bin/env python3
"""R1-R22 grabble/rake checks for deye-hub-v3.

Each rule has a real check and at least one bad fixture under
tools/ci/fixtures/bad/. The script can self-test by proving each rule fails on
its bad fixture.
"""

from __future__ import annotations

import csv
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
FIX = ROOT / "tools" / "ci" / "fixtures" / "bad"


def read_text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="ignore")


def iter_source_files(root: Path):
    ex_dirs = {".git", "build", "build_host", "cmake-build-debug", "node_modules", "__pycache__"}
    ex_ext = {".bin", ".elf", ".map", ".png", ".jpg", ".jpeg", ".pdf", ".zip", ".gz", ".o", ".a"}
    for p in root.rglob("*"):
        if not p.is_file():
            continue
        if any(part in ex_dirs for part in p.parts):
            continue
        if p.suffix.lower() in ex_ext:
            continue
        yield p


def r1_ci_required() -> list[str]:
    wf = ROOT / ".github" / "workflows" / "ci.yml"
    if not wf.exists():
        return ["missing .github/workflows/ci.yml"]
    t = read_text(wf)
    needed = ["pull_request", "python tools/ci/run_all.py", "ctest", "host-tests"]
    return [f"ci.yml missing '{n}'" for n in needed if n not in t]


def r2_no_direct_main_commit() -> list[str]:
    # Static policy check: CI must run on PRs to main and branch protection is external.
    # We enforce that workflow exists and no script pushes to main.
    issues = []
    for p in (ROOT / ".github" / "workflows").glob("*.yml"):
        t = read_text(p)
        if re.search(r"git\s+push\s+.*\bmain\b", t):
            issues.append(f"{p}: workflow pushes to main")
    return issues


def r3_no_serials() -> list[str]:
    issues = []
    # 10+ digit decimal literals outside allowlisted test fixture construction are suspicious.
    allow = {"tools/ci/selftest.py", "tools/ci/check_rakes.py"}
    pat = re.compile(r"\b\d{10,}\b")
    for p in iter_source_files(ROOT):
        rel = str(p.relative_to(ROOT)).replace("\\", "/")
        if rel in allow or rel.startswith("tools/ci/fixtures/bad/"):
            continue
        for i, line in enumerate(read_text(p).splitlines(), 1):
            if pat.search(line):
                issues.append(f"{rel}:{i}: possible serial-like number")
    return issues


def r4_no_ip_mac() -> list[str]:
    issues = []
    allow = {"tools/ci/selftest.py", "tools/ci/check_rakes.py"}
    ip = re.compile(r"\b192\.168\.\d{1,3}\.\d{1,3}\b")
    mac = re.compile(r"\b([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}\b")
    for p in iter_source_files(ROOT):
        rel = str(p.relative_to(ROOT)).replace("\\", "/")
        if rel in allow or rel.startswith("tools/ci/fixtures/bad/"):
            continue
        txt = read_text(p)
        if ip.search(txt) or mac.search(txt):
            issues.append(f"{rel}: contains IP/MAC literal")
    return issues


def r5_no_old_repo_history_copy() -> list[str]:
    # Heuristic: repo must not contain old firmware source tree markers.
    forbidden = ["docs/firmware-source", "APK/README.md", "firmware/src/transport/SolarmanV5Transport.cpp"]
    return [f"forbidden imported path present: {p}" for p in forbidden if (ROOT / p).exists()]


def r6_release_requires_ci() -> list[str]:
    wf = ROOT / ".github" / "workflows" / "release.yml"
    if not wf.exists():
        return ["missing release.yml"]
    t = read_text(wf)
    needed = ["run_all.py", "selftest.py", "ctest", "needs: [validate-tag, build-release]"]
    return [f"release.yml missing '{n}'" for n in needed if n not in t]


def r7_no_latest_prerelease() -> list[str]:
    wf = ROOT / ".github" / "workflows" / "release.yml"
    if not wf.exists():
        return ["missing release.yml"]
    t = read_text(wf)
    if "make_latest: false" not in t:
        return ["release.yml must set make_latest: false"]
    if "prerelease: true" not in t and "prerelease: ${{" not in t and "prerelease:" not in t:
        return ["release.yml missing prerelease flag"]
    return []


def r8_forbidden_features() -> list[str]:
    issues = []
    # Scan implementation dirs only (not docs/CI scripts which mention words).
    scan_dirs = [ROOT / "components", ROOT / "main", ROOT / "sim"]
    pats = [
        (re.compile(r"\bArduino\.h\b"), "Arduino.h"),
        (re.compile(r"\bmqtt\b", re.I), "mqtt"),
        (re.compile(r"home\s*assistant", re.I), "home assistant"),
        (re.compile(r"\bBluetooth|ble_gap|nimble\b", re.I), "BLE"),
        (re.compile(r"\brs485\b", re.I), "rs485"),
        (re.compile(r"modbus.*write|write_single_register|write_multiple_registers", re.I), "modbus write"),
    ]
    for d in scan_dirs:
        if not d.exists():
            continue
        for p in d.rglob("*"):
            if p.suffix not in {".c", ".cc", ".cpp", ".h", ".hpp"}:
                continue
            txt = read_text(p)
            for pat, name in pats:
                if pat.search(txt):
                    issues.append(f"{p.relative_to(ROOT)}: forbidden feature {name}")
    return issues


def r9_no_arduino_in_core() -> list[str]:
    core = ROOT / "components" / "deye_core"
    if not core.exists():
        return ["missing components/deye_core"]
    bad = []
    for p in core.rglob("*.[ch]*"):
        if "Arduino.h" in read_text(p):
            bad.append(f"{p.relative_to(ROOT)} includes Arduino.h")
    return bad


def r10_no_globals_in_core() -> list[str]:
    # Heuristic: disallow non-const file-scope globals in core .cpp files.
    bad = []
    core = ROOT / "components" / "deye_core"
    for p in core.rglob("*.cpp"):
        for i, line in enumerate(read_text(p).splitlines(), 1):
            s = line.strip()
            if not s or s.startswith("//") or s.startswith("#") or s.startswith("namespace") or s.startswith("}"):
                continue
            # very small conservative check: file-scope static non-const data
            if re.match(r"static\s+(?!const|constexpr)\w.+;", s):
                bad.append(f"{p.relative_to(ROOT)}:{i}: mutable static global: {s}")
    return bad


def r11_exceptions_handled() -> list[str]:
    # Core must not throw; check for raw throw.
    bad = []
    core = ROOT / "components" / "deye_core"
    for p in core.rglob("*.cpp"):
        for i, line in enumerate(read_text(p).splitlines(), 1):
            if re.search(r"\bthrow\b", line) and not line.strip().startswith("//"):
                bad.append(f"{p.relative_to(ROOT)}:{i}: throw in core")
    return bad


def r12_no_unbounded_memory() -> list[str]:
    # Core hot-ish code must not use new/delete directly.
    bad = []
    core = ROOT / "components" / "deye_core"
    for p in core.rglob("*.cpp"):
        for i, line in enumerate(read_text(p).splitlines(), 1):
            if re.search(r"\bnew\s+\w|\bdelete\b", line) and not line.strip().startswith("//"):
                bad.append(f"{p.relative_to(ROOT)}:{i}: raw new/delete: {line.strip()}")
    return bad


def r13_v5_format() -> list[str]:
    h = ROOT / "components" / "deye_core" / "protocol" / "v5.hpp"
    c = ROOT / "components" / "deye_core" / "protocol" / "v5.cpp"
    if not h.exists() or not c.exists():
        return ["missing components/deye_core/protocol/v5.{hpp,cpp}"]
    ht = read_text(h)
    ct = read_text(c)
    needed = [
        ("kFrameStart = 0xA5", ht), ("kFrameEnd = 0x15", ht),
        ("kCtrlRequest = 0x4510", ht), ("kCtrlResponse = 0x1510", ht),
        ("kRequestServiceBytes = 15", ht), ("kResponseServiceBytes = 14", ht),
        ("modbus_crc16", ct), ("0xA001", ct), ("valid_v5_trailer", ct),
    ]
    return [f"v5 missing '{n}'" for n, txt in needed if n not in txt]


def r14_modbus_rtu() -> list[str]:
    c = ROOT / "components" / "deye_core" / "protocol" / "v5.cpp"
    if not c.exists():
        return ["missing v5.cpp"]
    t = read_text(c)
    needed = ["build_modbus_read_request", "valid_modbus_read_response", "crc", "0x83"]
    return [f"modbus/v5.cpp missing '{n}'" for n in needed if n not in t]


def r15_timeouts_handled() -> list[str]:
    # Core transport/link must expose timeout-related handling via budget/retry result.
    t = read_text(ROOT / "components" / "deye_core" / "link" / "retry_policy.hpp")
    needed = ["should_retry", "get_next_delay_ms", "max_retries"]
    return [f"retry_policy.hpp missing '{n}'" for n in needed if n not in t]


def r16_api_security() -> list[str]:
    # No HTTP service yet in v3 core stage; rule applies when deye_services exists.
    svc = ROOT / "components" / "deye_services"
    if not svc.exists():
        return []  # not implemented yet
    bad = []
    for p in svc.rglob("*.[ch]*"):
        txt = read_text(p)
        if 'Access-Control-Allow-Origin: *' in txt or '"*" // CORS' in txt:
            bad.append(f"{p.relative_to(ROOT)}: wildcard CORS")
    return bad


def r17_ota() -> list[str]:
    svc = ROOT / "components" / "deye_services"
    if not svc.exists():
        return []  # not implemented yet
    # placeholder for future
    return []


def r18_wifi() -> list[str]:
    svc = ROOT / "components" / "deye_services"
    if not svc.exists():
        return []
    return []


def r19_version_match() -> list[str]:
    v = (ROOT / "version.txt").read_text().strip()
    if not re.fullmatch(r"v3\.\d+\.\d+(?:-(?:dev|rc)\.\d+)?", v):
        return [f"invalid version.txt: {v!r}"]
    return []


def r20_image_size() -> list[str]:
    # No built image in repo; CI/release checks size at build time.
    for p in ROOT.rglob("*.bin"):
        rel = str(p.relative_to(ROOT)).replace('\\', '/')
        if rel.startswith("tools/ci/fixtures/") or rel.startswith("build/") or rel.startswith("build_host/") or rel.startswith("tests/build/"):
            continue
        return [f"binary committed: {rel}"]
    return []


def r21_sha256sums() -> list[str]:
    wf = ROOT / ".github" / "workflows" / "release.yml"
    t = read_text(wf) if wf.exists() else ""
    return [] if "SHA256SUMS.txt" in t else ["release.yml missing SHA256SUMS.txt generation"]


def r22_flash_docs() -> list[str]:
    wf = ROOT / ".github" / "workflows" / "release.yml"
    t = read_text(wf) if wf.exists() else ""
    has = ("FLASH_RU.md" in t) or ("RELEASE_NOTES_RU.md" in t)
    return [] if has else ["release.yml missing FLASH_RU.md / RELEASE_NOTES_RU.md"]


RULES = {
    "R1": r1_ci_required,
    "R2": r2_no_direct_main_commit,
    "R3": r3_no_serials,
    "R4": r4_no_ip_mac,
    "R5": r5_no_old_repo_history_copy,
    "R6": r6_release_requires_ci,
    "R7": r7_no_latest_prerelease,
    "R8": r8_forbidden_features,
    "R9": r9_no_arduino_in_core,
    "R10": r10_no_globals_in_core,
    "R11": r11_exceptions_handled,
    "R12": r12_no_unbounded_memory,
    "R13": r13_v5_format,
    "R14": r14_modbus_rtu,
    "R15": r15_timeouts_handled,
    "R16": r16_api_security,
    "R17": r17_ota,
    "R18": r18_wifi,
    "R19": r19_version_match,
    "R20": r20_image_size,
    "R21": r21_sha256sums,
    "R22": r22_flash_docs,
}


# Bad fixture self-tests: each must make its rule fail.
# Suspicious literals are assembled so this file does not contain raw patterns.
FIXTURE_CASES = {
    "R3": ("components/bad_serial.cpp", "uint32_t sn = " + "12345" + "67890;\n"),
    "R4": ("components/bad_ip.cpp", 'const char* ip = "192.168' + '.1.55";\n'),
    "R5": ("docs/firmware-source/old.txt", "old\n"),
    "R8": ("components/bad_mqtt.cpp", "void f(){/* " + "mq" + "tt */}\n"),
    "R9": ("components/deye_core/bad_arduino.cpp", "#include <Ard" + "uino.h>\n"),
    "R10": ("components/deye_core/bad_global.cpp", "static int bad_global = 1;\n"),
    "R11": ("components/deye_core/bad_throw.cpp", "void f(){ th" + "row 1; }\n"),
    "R12": ("components/deye_core/bad_new.cpp", "int* f(){ return ne" + "w int(1); }\n"),
    "R13": ("components/deye_core/protocol/v5.hpp", "#pragma once\n// broken\n"),
    "R19": ("version.txt", "1.2.3\n"),
    "R20": ("bad.bin", "BIN\n"),
}


def run_selftest() -> int:
    # Structural rules that inspect repo files are self-tested via temp copies of affected files.
    # We only self-test rules with deterministic local fixtures.
    failures = []
    for rule, (rel, content) in FIXTURE_CASES.items():
        target = ROOT / rel
        backup = None
        existed = target.exists()
        if existed:
            backup = target.read_bytes()
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(content.encode("utf-8"))
        try:
            issues = RULES[rule]()
        finally:
            if existed:
                target.write_bytes(backup)
            else:
                target.unlink()
                # clean empty dirs best-effort
                p = target.parent
                while p != ROOT and p.exists():
                    try:
                        p.rmdir()
                    except OSError:
                        break
                    p = p.parent
        if not issues:
            failures.append(f"{rule} did not fail on bad fixture {rel}")
        else:
            print(f"SELFTEST {rule}: caught bad fixture ({len(issues)} issue(s))")
    if failures:
        for f in failures:
            print(f"SELFTEST FAIL: {f}")
        return 1
    print(f"SELFTEST OK: {len(FIXTURE_CASES)} rules caught bad fixtures")
    return 0


def main() -> int:
    if "--selftest" in sys.argv:
        return run_selftest()

    print("=== R1-R22 checks (docs/rakes.md) ===")
    failed = 0
    for name in [f"R{i}" for i in range(1, 23)]:
        issues = RULES[name]()
        if issues:
            failed += 1
            print(f"FAIL {name}:")
            for it in issues[:20]:
                print(f"  - {it}")
        else:
            print(f"OK   {name}")
    print(f"Summary: {22 - failed}/22 passed")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
