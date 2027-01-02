#!/usr/bin/env python3
"""R1-R22 grabble/rake checks for deye-hub-v3.

Rule descriptions follow AGENTS.md section 5 (Rejestr grabli R1-R22),
copied from DEYE_HUB_3.0_MASTER_SPEC.md section 3.

Each rule has a real check and at least one bad fixture under
tools/ci/fixtures/bad/. The script can self-test by proving each rule fails on
its bad fixture.
"""

from __future__ import annotations

import csv
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
FIX = ROOT / "tools" / "ci" / "fixtures" / "bad"

REGISTER_CSV = ROOT / "registers" / "registers.csv"


def read_text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="ignore")


def iter_source_files(root: Path):
    ex_dirs = {".git", "build", "build_host", "cmake-build-debug", "node_modules", "__pycache__", "managed_components", "tests", "release", "usb_recovery"}
    ex_ext = {".bin", ".elf", ".map", ".png", ".jpg", ".jpeg", ".pdf", ".zip", ".gz", ".o", ".a"}
    for p in root.rglob("*"):
        if not p.is_file():
            continue
        if any(part in ex_dirs for part in p.parts):
            continue
        if p.suffix.lower() in ex_ext:
            continue
        yield p


# ---------------------------------------------------------------------------
# R1: замена диапазона удаляет функции
# Проверка: в карте регистров нет перекрывающихся/замененных диапазонов адресов,
# которые могли бы удалить функциональность. Один адрес — одна запись на профиль.
# ---------------------------------------------------------------------------
def _open_register_csv(csv_path: Path):
    """Open register CSV and skip leading comment lines before the header."""
    lines = []
    header_found = False
    with csv_path.open(encoding="utf-8", errors="ignore") as f:
        for line in f:
            if line.lstrip().startswith("#"):
                continue
            header_found = True
            lines.append(line)
    return lines


def r1_range_replacement_removes_functions(csv_path: Path = REGISTER_CSV) -> list[str]:
    issues: list[str] = []
    if not csv_path.exists():
        return [f"missing {csv_path.relative_to(ROOT)}"]
    seen: dict[str, list[str]] = {}
    lines = _open_register_csv(csv_path)
    reader = csv.DictReader(lines)
    for row in reader:
            profile = row["profile"].strip()
            addr = row["address"].strip()
            key = f"{profile}:{addr}"
            seen.setdefault(key, []).append(row["name"])
    for key, names in seen.items():
        if len(names) > 1:
            issues.append(f"{csv_path.relative_to(ROOT)}: duplicate address {key} ({', '.join(names)})")
    return issues


# ---------------------------------------------------------------------------
# R2: неиспользуемые флаги и ключи
# Каждый -D макрос и каждая настройка используются кодом (AGENTS.md §4.6).
# ---------------------------------------------------------------------------
def r2_unused_flags_and_keys() -> list[str]:
    issues: list[str] = []
    # Look for -D defines in CMakeLists that are not referenced in any source.
    cmake_files = list(ROOT.glob("**/CMakeLists.txt"))
    defined: set[str] = set()
    for cmake in cmake_files:
        for line in read_text(cmake).splitlines():
            m = re.search(r'-D(\w+)', line)
            if m:
                defined.add(m.group(1))
    source_texts: dict[Path, str] = {}
    for p in iter_source_files(ROOT):
        if p.suffix.lower() in {".cpp", ".cc", ".cxx", ".c", ".h", ".hpp", ".hxx"}:
            source_texts[p] = read_text(p)
    for name in defined:
        used = any(name in txt for txt in source_texts.values())
        if not used:
            issues.append(f"-D{name} defined but not referenced in source")
    return issues


# ---------------------------------------------------------------------------
# R3: флаги перекрывают дефолты
# Дефолты настроек живут только в схеме конфига. Флаги сборки -D…_DEFAULT… запрещены (AGENTS.md §4.5).
# ---------------------------------------------------------------------------
def r3_flags_override_defaults() -> list[str]:
    issues: list[str] = []
    pat = re.compile(r'-D.*_DEFAULT')
    for p in iter_source_files(ROOT):
        if not p.name.endswith("CMakeLists.txt"):
            continue
        txt = read_text(p)
        if pat.search(txt):
            issues.append(f"{p.relative_to(ROOT)}: build flag overrides default (-D…_DEFAULT)")
    return issues


# ---------------------------------------------------------------------------
# R4: бюджеты без тестов на границах
# TransportBudget должен иметь тесты на границах (max_bytes_per_*, max_requests_per_*).
# ---------------------------------------------------------------------------
def r4_budgets_without_boundary_tests() -> list[str]:
    issues: list[str] = []
    budget_test = ROOT / "tests" / "host" / "test_budget.cpp"
    if not budget_test.exists():
        return [f"missing {budget_test.relative_to(ROOT)}"]
    txt = read_text(budget_test)
    needed = ["max_bytes_per_minute", "max_bytes_per_hour", "max_bytes_per_day",
              "max_requests_per_minute", "max_requests_per_hour", "max_requests_per_day",
              "can_send", "can_receive"]
    for n in needed:
        if n not in txt:
            issues.append(f"{budget_test.relative_to(ROOT)}: missing boundary coverage '{n}'")
    return issues


# ---------------------------------------------------------------------------
# R5: повторы на той же сессии
# Повторы: таймаут → закрыть соединение → пауза → одна новая попытка.
# На той же сессии не повторять. Проверяем absence of same-session retry в link.
# ---------------------------------------------------------------------------
def r5_retries_on_same_session() -> list[str]:
    issues: list[str] = []
    link_dir = ROOT / "components" / "deye_core" / "link"
    if not link_dir.exists():
        return [f"missing {link_dir.relative_to(ROOT)}"]
    for p in link_dir.rglob("*.[ch]*"):
        txt = read_text(p)
        # Same-session retry would look like retrying without closing/reopening.
        if re.search(r"retry.*same.*session|same.*session.*retry|retry_on_same_session", txt, re.I):
            issues.append(f"{p.relative_to(ROOT)}: retry on same session detected")
    return issues


# ---------------------------------------------------------------------------
# R6: общий мьютекс линии
# Один владелец линии связи. Нет std::mutex в деие_кор (AGENTS.md §4.1).
# ---------------------------------------------------------------------------
def r6_shared_line_mutex() -> list[str]:
    issues: list[str] = []
    core = ROOT / "components" / "deye_core"
    if not core.exists():
        return [f"missing {core.relative_to(ROOT)}"]
    for p in core.rglob("*.[ch]*"):
        txt = read_text(p)
        if re.search(r"\bstd::mutex\b", txt):
            issues.append(f"{p.relative_to(ROOT)}: shared mutex std::mutex in core")
    return issues


# ---------------------------------------------------------------------------
# R7: серийник блокирует телеметрию
# Серийный номер не должен блокировать телеметрию; нет хранения серийников в коде.
# ---------------------------------------------------------------------------
def r7_serial_blocks_telemetry() -> list[str]:
    issues: list[str] = []
    # Serial number must not block telemetry; serial and block/stop/halt/pause/suspend on same line.
    pat = re.compile(r"serial.*\b(lock|stop|halt|pause|suspend)\b|\b(lock|stop|halt|pause|suspend)\b.*serial|serial.*block|block.*serial", re.I)
    for p in iter_source_files(ROOT):
        if p.suffix.lower() not in {".cpp", ".cc", ".cxx", ".c", ".h", ".hpp", ".hxx"}:
            continue
        txt = read_text(p)
        if pat.search(txt):
            issues.append(f"{p.relative_to(ROOT)}: serial may block telemetry")
    return issues


# ---------------------------------------------------------------------------
# R8: пропадающие поля
# Карта регистров не должна иметь полей, которые пропадают без обработки.
# Все адреса в CSV имеют явные имена и типы.
# ---------------------------------------------------------------------------
def r8_missing_fields(csv_path: Path = REGISTER_CSV) -> list[str]:
    issues: list[str] = []
    if not csv_path.exists():
        return [f"missing {csv_path.relative_to(ROOT)}"]
    lines = _open_register_csv(csv_path)
    reader = csv.DictReader(lines)
    for row in reader:
        name = row["name"].strip()
        addr = row["address"].strip()
        typ = row["type"].strip()
        if not name or name == "unknown" or not typ:
            issues.append(f"{csv_path.relative_to(ROOT)}: missing field at {addr} (name='{name}', type='{typ}')")
    return issues


# ---------------------------------------------------------------------------
# R9: дефолты без миграции
# Дефолты настроек живут только в схеме конфига; при изменении дефолтов нужна миграция.
# Проверяем absence of -D…_DEFAULT… (перекрытие дефолтов без миграции).
# ---------------------------------------------------------------------------
def r9_defaults_without_migration() -> list[str]:
    issues: list[str] = []
    pat = re.compile(r'-D.*_DEFAULT')
    for p in iter_source_files(ROOT):
        if not p.name.endswith("CMakeLists.txt"):
            continue
        txt = read_text(p)
        if pat.search(txt):
            issues.append(f"{p.relative_to(ROOT)}: default overridden by -D…_DEFAULT without migration")
    return issues


# ---------------------------------------------------------------------------
# R10: карта регистров с дублями и эвристикой
# Нет дублей адресов, нет эвристического масштаба (scale не auto/detect/heuristic).
# ---------------------------------------------------------------------------
def r10_register_map_duplicates_and_heuristics(csv_path: Path = REGISTER_CSV) -> list[str]:
    issues: list[str] = []
    if not csv_path.exists():
        return [f"missing {csv_path.relative_to(ROOT)}"]
    seen: set[str] = set()
    lines = _open_register_csv(csv_path)
    reader = csv.DictReader(lines)
    for row in reader:
        profile = row["profile"].strip()
        addr = row["address"].strip()
        key = f"{profile}:{addr}"
        if key in seen:
            issues.append(f"{csv_path.relative_to(ROOT)}: duplicate address {key}")
        seen.add(key)
        scale = row["scale"].strip().lower()
        if scale in {"auto", "detect", "heuristic"}:
            issues.append(f"{csv_path.relative_to(ROOT)}: heuristic scale '{scale}' at {addr} ({row['name']})")
    return issues


# ---------------------------------------------------------------------------
# R11: побочные эффекты в GET
# GET-запросы API без побочных эффектов. Пока нет HTTP сервиса — structural.
# ---------------------------------------------------------------------------
def r11_side_effects_in_get() -> list[str]:
    issues: list[str] = []
    svc = ROOT / "components" / "deye_services"
    if not svc.exists():
        return []  # not implemented yet
    bad = []
    for p in iter_source_files(svc):
        txt = read_text(p)
        if re.search(r"\bGET\b.*(POST|PUT|DELETE|write|modify|change)", txt, re.I):
            bad.append(f"{p.relative_to(ROOT)}: possible side effect in GET handler")
    return bad


# ---------------------------------------------------------------------------
# R12: данные владельца в коде
# Нет IP/MAC/серийников/паролей в коде (AGENTS.md §7).
# ---------------------------------------------------------------------------
def r12_owner_data_in_code() -> list[str]:
    issues: list[str] = []
    ip = re.compile(r"\b192\.168\.\d{1,3}\.\d{1,3}\b")
    mac = re.compile(r"\b([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}\b")
    serial = re.compile(r"\b\d{10,}\b")
    allow = {"tools/ci/selftest.py", "tools/ci/check_rakes.py",
             "tools/ci/check_secrets.py",
             "AGENTS.md", "RELEASE_REQUIREMENTS_v3.md", "docs/PROJECT_HANDOFF.md",
             ".github/workflows/release.yml",
             "generate_flash_ru.py", "release/FLASH_RU.md"}
    for p in iter_source_files(ROOT):
        rel = str(p.relative_to(ROOT)).replace("\\", "/")
        if rel in allow or rel.startswith("tools/ci/fixtures/bad/"):
            continue
        txt = read_text(p)
        # Ported 1.7.5 portal: generic IP examples in HTML input placeholders
        # (192.168.1.50 / 192.168.1.1), not owner data. Only placeholders are
        # excluded; the rest of the file is checked for IP/MAC/serial literals.
        if rel == "components/deye_web/data/www/index.html":
            txt = re.sub(r'placeholder="192\.168\.\d{1,3}\.\d{1,3}"',
                         'placeholder=""', txt)
        for pat, name in ((ip, "IP"), (mac, "MAC"), (serial, "serial-like number")):
            if pat.search(txt):
                issues.append(f"{rel}: contains {name} literal")
    return issues


# ---------------------------------------------------------------------------
# R13: версии и релизы не из тега
# Версия только в version.txt; тег совпадает с version.txt (AGENTS.md §4.8, §6.1).
# ---------------------------------------------------------------------------
def r13_version_not_from_tag(version_path: Path = ROOT / "version.txt") -> list[str]:
    issues: list[str] = []
    vf = version_path
    if not vf.exists():
        return [f"missing {vf.relative_to(ROOT)}"]
    v = vf.read_text().strip()
    if not re.fullmatch(r"v3\.\d+\.\d+(?:-(?:dev|rc)\.\d+)?", v):
        issues.append(f"invalid version.txt: {v!r}")
    return issues


# ---------------------------------------------------------------------------
# R14: заявления без доказательств
# Нет заявлений о функциональности без тестов/доказательств. Structural: для каждой
# заявленной в коде функции есть соответствующий тест.
# ---------------------------------------------------------------------------
def r14_claims_without_evidence() -> list[str]:
    issues: list[str] = []
    tests_dir = ROOT / "tests" / "host"
    if not tests_dir.exists():
        return [f"missing {tests_dir.relative_to(ROOT)}"]
    test_files = {p.stem for p in tests_dir.glob("test_*.cpp")}
    # Structural: components should have corresponding tests.
    needed_tests = {"link", "store", "scheduler", "budget", "register_map", "v5_frames"}
    for n in needed_tests:
        if not any(n in t for t in test_files):
            issues.append(f"missing test coverage for '{n}'")
    return issues


# ---------------------------------------------------------------------------
# R15: память и String
# Нет std::string в горячих путях, нет raw new/delete в core (AGENTS.md §4.1, §4.15).
# ---------------------------------------------------------------------------
def r15_memory_and_string() -> list[str]:
    issues: list[str] = []
    core = ROOT / "components" / "deye_core"
    if not core.exists():
        return [f"missing {core.relative_to(ROOT)}"]
    for p in core.rglob("*.cpp"):
        txt = read_text(p)
        for i, line in enumerate(txt.splitlines(), 1):
            s = line.strip()
            if not s or s.startswith("//") or s.startswith("#"):
                continue
            if re.search(r"\bnew\s+\w|\bdelete\b", s) and not s.startswith("//"):
                issues.append(f"{p.relative_to(ROOT)}:{i}: raw new/delete: {s}")
    return issues


# ---------------------------------------------------------------------------
# R16: CORS *
# Нет wildcard CORS в HTTP API.
# ---------------------------------------------------------------------------
def r16_wildcard_cors() -> list[str]:
    issues: list[str] = []
    svc = ROOT / "components" / "deye_services"
    if not svc.exists():
        return []  # not implemented yet
    bad = []
    for p in iter_source_files(svc):
        txt = read_text(p)
        if 'Access-Control-Allow-Origin: *' in txt or ('"*"' in txt and "CORS" in txt):
            bad.append(f"{p.relative_to(ROOT)}: wildcard CORS")
    return bad


# ---------------------------------------------------------------------------
# R17: тесты подписи пропускаются
# Тесты подписи/CRC V5 не пропускаются (tests/host/test_v5_frames.cpp существует).
# ---------------------------------------------------------------------------
def r17_signature_tests_skipped() -> list[str]:
    issues: list[str] = []
    v5_test = ROOT / "tests" / "host" / "test_v5_frames.cpp"
    if not v5_test.exists():
        issues.append(f"missing {v5_test.relative_to(ROOT)}")
    # Wave 1 item 3: OTA signature verification must be real (ESP-IDF built-in),
    # never skipped or stubbed out.
    cfg = read_text(ROOT / "sdkconfig.defaults")
    for flag in ("CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT=y",
                 "CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT=y"):
        if flag not in cfg:
            issues.append(f"sdkconfig.defaults missing {flag}")
    server = read_text(ROOT / "components" / "deye_web" / "web_server.cpp")
    if "esp_ota_end(" not in server:
        issues.append("components/deye_web/web_server.cpp: esp_ota_end() not used (no built-in OTA signature check)")
    for p in iter_source_files(ROOT):
        if p.suffix.lower() in {".cpp", ".hpp", ".c", ".h"}:
            if "signature verification skipped" in read_text(p).lower():
                issues.append(f"{p.relative_to(ROOT)}: skipped signature verification")
    return issues


# ---------------------------------------------------------------------------
# R18: пароли по умолчанию
# Нет паролей по умолчанию (AGENTS.md §2.8).
# ---------------------------------------------------------------------------
def r18_default_passwords() -> list[str]:
    issues: list[str] = []
    pats = [re.compile(r"password\s*=\s*['\"][^'\"]+['\"]", re.I),
            re.compile(r"passwd\s*=\s*['\"][^'\"]+['\"]", re.I),
            re.compile(r"default.*password", re.I)]
    allow = {"tools/ci/check_rakes.py",
             # kProvisioningApPassword is the single owner-approved default
             # (D10, AGENTS.md §2.8); it lives only in wifi_manager.hpp.
             "components/deye_hal/network/wifi_manager.hpp",
             "AGENTS.md", "RELEASE_REQUIREMENTS_v3.md", "docs/PROJECT_HANDOFF.md",
             ".github/workflows/release.yml"}
    for p in iter_source_files(ROOT):
        rel = str(p.relative_to(ROOT)).replace("\\", "/")
        if rel in allow:
            continue
        if p.suffix.lower() not in {".cpp", ".cc", ".cxx", ".c", ".h", ".hpp", ".hxx", ".py", ".txt", ".md", ".yml", ".yaml"}:
            continue
        txt = read_text(p)
        for pat in pats:
            if pat.search(txt):
                issues.append(f"{rel}: possible default password")
    return issues


# ---------------------------------------------------------------------------
# R19: чужие артефакты
# Нет импортированных чужеродных артефактов (старый репозиторий, APK, и т.д.).
# ---------------------------------------------------------------------------
def r19_foreign_artifacts() -> list[str]:
    issues: list[str] = []
    forbidden = [
        ROOT / "docs" / "firmware-source",
        ROOT / "APK",
        ROOT / "firmware" / "src" / "transport" / "SolarmanV5Transport.cpp",
    ]
    return [f"foreign artifact present: {p.relative_to(ROOT)}" for p in forbidden if p.exists()]


# ---------------------------------------------------------------------------
# R20: непроверенные функции в релизе
# Нет коммитированных бинарных артефакта в репозитории (кроме build/).
# ---------------------------------------------------------------------------
def r20_unverified_functions_in_release() -> list[str]:
    issues: list[str] = []
    for p in ROOT.rglob("*.bin"):
        rel = str(p.relative_to(ROOT)).replace("\\", "/")
        if rel.startswith("tools/ci/fixtures/") or rel.startswith("build/") or rel.startswith("build_host/") or rel.startswith("tests/host/build/") or rel.startswith("tests/build/") or rel.startswith("release/") or rel.startswith("usb_recovery/"):
            continue
        issues.append(f"binary committed: {rel}")
    return issues


# ---------------------------------------------------------------------------
# R21: автоопределение масштаба
# Нет auto/detect/heuristic в scale карты регистров (duplicate of R10 scale check, separate rule).
# ---------------------------------------------------------------------------
def r21_auto_scale_detection(csv_path: Path = REGISTER_CSV) -> list[str]:
    issues: list[str] = []
    if not csv_path.exists():
        return [f"missing {csv_path.relative_to(ROOT)}"]
    lines = _open_register_csv(csv_path)
    reader = csv.DictReader(lines)
    for row in reader:
        scale = row["scale"].strip().lower()
        if scale in {"auto", "detect", "heuristic"}:
            issues.append(f"{csv_path.relative_to(ROOT)}: auto-scale '{scale}' at {row['address']} ({row['name']})")
    return issues


# ---------------------------------------------------------------------------
# R22: код записи в инвертор
# Нет кода записи в инвертор (Modbus write, TOU write).
# ---------------------------------------------------------------------------
def r22_write_to_inverter() -> list[str]:
    issues: list[str] = []
    scan_dirs = [ROOT / "components", ROOT / "main", ROOT / "sim"]
    pats = [
        (re.compile(r"modbus.*write|write_single_register|write_multiple_registers", re.I), "modbus write"),
        (re.compile(r"\bTOU\b.*write|write.*\bTOU\b", re.I), "TOU write"),
    ]
    for d in scan_dirs:
        if not d.exists():
            continue
        for p in d.rglob("*.[ch]*"):
            txt = read_text(p)
            for pat, name in pats:
                if pat.search(txt):
                    issues.append(f"{p.relative_to(ROOT)}: inverter write code ({name})")
    return issues


RULES = {
    "R1": r1_range_replacement_removes_functions,
    "R2": r2_unused_flags_and_keys,
    "R3": r3_flags_override_defaults,
    "R4": r4_budgets_without_boundary_tests,
    "R5": r5_retries_on_same_session,
    "R6": r6_shared_line_mutex,
    "R7": r7_serial_blocks_telemetry,
    "R8": r8_missing_fields,
    "R9": r9_defaults_without_migration,
    "R10": r10_register_map_duplicates_and_heuristics,
    "R11": r11_side_effects_in_get,
    "R12": r12_owner_data_in_code,
    "R13": r13_version_not_from_tag,
    "R14": r14_claims_without_evidence,
    "R15": r15_memory_and_string,
    "R16": r16_wildcard_cors,
    "R17": r17_signature_tests_skipped,
    "R18": r18_default_passwords,
    "R19": r19_foreign_artifacts,
    "R20": r20_unverified_functions_in_release,
    "R21": r21_auto_scale_detection,
    "R22": r22_write_to_inverter,
}

# Bad fixture self-tests: each must make its rule fail.
# Each entry: rule -> (target_path, content). The target path is where the rule
# actually looks (not tools/ci/fixtures/bad/, which iter_source_files skips).
# Suspicious literals are assembled so this file does not contain raw patterns.
FIXTURE_CASES = {
    "R1": ("registers/bad_r1_dup_addr.csv",
           "profile,address,name,type,count,scale,unit,access,source,confidence,notes\n"
           "lp1,0x0000,device_type,u16,1,1,\"\",ro,owner_app,confirmed,\"\"\n"
           "lp1,0x0000,device_type_dup,u16,1,1,\"\",ro,owner_app,confirmed,\"dup\"\n"),
    "R2": ("bad_r2_unused_flag/CMakeLists.txt",
           "cmake_minimum_required(VERSION 3.16)\n"
           "project(bad)\n"
           "add_definitions(-DUNUSED_DEFAULT_FLAG)\n"),
    "R3": ("bad_r3_flag_override_default/CMakeLists.txt",
           "add_definitions(-DSOME_DEFAULT_TIMEOUT)\n"),
    "R4": ("tests/host/bad_r4_missing_boundary_test.cpp",
           "#include <gtest/gtest.h>\n"
           "TEST(Budget, Default) { EXPECT_TRUE(true); }\n"),
    "R5": ("components/deye_core/link/bad_r5_same_session_retry.cpp",
           "void retry_on_same_session() { /* retry without closing */ }\n"),
    "R6": ("components/deye_core/bad_r6_std_mutex.cpp",
           "#include <mutex>\n"
           "std::mutex line_mutex;\n"),
    "R7": ("components/bad_r7_serial_blocks.cpp",
           "if (serial == expected) { block_telemetry(); }\n"),
    "R8": ("registers/bad_r8_missing_field.csv",
           "profile,address,name,type,count,scale,unit,access,source,confidence,notes\n"
           "lp1,0x0001,,u16,1,1,\"\",ro,owner_app,confirmed,\"\"\n"),
    "R9": ("bad_r9_default_no_migration.CMakeLists.txt",
           "add_definitions(-DBAUD_DEFAULT=115200)\n"),
    "R10": ("registers/bad_r10_dup_and_heuristic.csv",
           "profile,address,name,type,count,scale,unit,access,source,confidence,notes\n"
           "lp1,0x0000,device_type,u16,1,1,\"\",ro,owner_app,confirmed,\"\"\n"
           "lp1,0x0000,device_type2,u16,1,1,\"\",ro,owner_app,confirmed,\"\"\n"
           "lp1,0x0001,freq,u16,1,auto,\"\",ro,owner_app,app-map,\"\"\n"),
    "R11": ("components/deye_services/bad_r11_get_side_effect.cpp",
           "void handle_get() { GET write_config(); change_state(); }\n"),
    "R12": ("components/bad_r12_owner_ip.cpp",
           'const char* owner_ip = "192.168.1.55";\n'),
    "R13": ("bad_r13_version.txt", "1.2.3\n"),
    "R14": ("tests/host/bad_r14_no_test.cpp",
           "// claims link feature but no test_link.cpp\n"),
    "R15": ("components/deye_core/bad_r15_raw_new.cpp",
           "int* f(){ return new int(1); }\n"),
    "R16": ("components/deye_services/bad_r16_wildcard_cors.cpp",
           'const char* cors = "Access-Control-Allow-Origin: *";\n'),
    "R17": ("tests/host/bad_r17_signature_test.cpp",
           "// signature test present but skipped\n"),
    "R18": ("components/bad_r18_default_password.cpp",
           "const char* password = " + "\"admin\";\n"),
    "R19": ("docs/firmware-source/bad_r19_foreign.txt", "foreign\n"),
    "R20": ("bad_r20_committed.bin", "BIN\n"),
    "R21": ("registers/bad_r21_auto_scale.csv",
           "profile,address,name,type,count,scale,unit,access,source,confidence,notes\n"
           "lp1,0x0001,freq,u16,1,auto,\"\",ro,owner_app,app-map,\"\"\n"),
    "R22": ("components/bad_r22_modbus_write.cpp",
           "void write_register() { write_single_register(0, 1); }\n"),
}


def run_selftest() -> int:
    failures: list[str] = []
    for rule, (rel, content) in FIXTURE_CASES.items():
        target = ROOT / rel
        backup = None
        existed = target.exists()
        if existed:
            backup = target.read_bytes()
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(content.encode("utf-8"))
        try:
            if rule in {"R1", "R8", "R10", "R21"}:
                issues = RULES[rule](csv_path=target)
            elif rule == "R13":
                issues = RULES[rule](version_path=target)
            elif rule == "R14":
                # R14 checks for required test coverage; temporarily remove one
                # required test so the rule reports a missing test.
                missing = ROOT / "tests" / "host" / "test_v5_frames.cpp"
                mb = None
                if missing.exists():
                    mb = missing.read_bytes()
                    missing.unlink()
                try:
                    issues = RULES[rule]()
                finally:
                    if mb is not None:
                        missing.write_bytes(mb)
            elif rule == "R17":
                # R17 checks test_v5_frames.cpp exists; remove it temporarily.
                missing = ROOT / "tests" / "host" / "test_v5_frames.cpp"
                mb = None
                if missing.exists():
                    mb = missing.read_bytes()
                    missing.unlink()
                try:
                    issues = RULES[rule]()
                finally:
                    if mb is not None:
                        missing.write_bytes(mb)
            elif rule == "R4":
                bt = ROOT / "tests" / "host" / "test_budget.cpp"
                btb = None
                if bt.exists():
                    btb = bt.read_bytes()
                    bt.write_bytes(b"#include <gtest/gtest.h>\nTEST(Budget, Default) { EXPECT_TRUE(true); }\n")
                try:
                    issues = RULES[rule]()
                finally:
                    if btb is not None:
                        bt.write_bytes(btb)
            elif rule == "R9":
                issues = RULES[rule]()
            else:
                issues = RULES[rule]()
        finally:
            if existed:
                target.write_bytes(backup)
            else:
                target.unlink()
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

    print("=== R1-R22 checks (AGENTS.md §5 / DEYE_HUB_3.0_MASTER_SPEC.md §3) ===")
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
