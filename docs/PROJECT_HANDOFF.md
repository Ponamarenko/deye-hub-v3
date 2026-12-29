# PROJECT HANDOFF - Deye Hub v3

## Current Status

**Branch:** `main` (commit `83c5142`, PR #16 merged)
**Version:** v3.0.0-dev.1
**Milestone:** M0 — Основание и ядро (core host-verified) + web UI + v1.7.x adaptation

## Test Results

Host test suite built against GoogleTest 1.15 with GCC 14.2.0:

```bash
cmake -S tests/host -B build/host -DCMAKE_CXX_FLAGS="-std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build/host -j4
ctest --test-dir build/host --output-on-failure
```

Core (`components/deye_core/`) and simulator (`sim/`) translation units are compiled with
`-fno-exceptions -fno-rtti -Wall -Wextra -Werror` via per-source `COMPILE_OPTIONS`
(GoogleTest translation units keep exceptions/RTTI).

**13/13 CTest suites passed, 107/107 GoogleTest cases passed, ASan/UBSan clean.**

| Test Suite | Cases |
|------------|-------|
| LinkFSM | 6 |
| LinkFactory | 9 |
| Store | 9 |
| Scheduler | 8 |
| SchedulerDeterministic | 12 |
| Transport | 4 |
| Lsw5Simulator | 11 |
| Lsw5SimulatorASan | 8 |
| Retry | 7 |
| Budget | 7 |
| RegisterMap | 10 |
| V5Frames | 8 |
| Survey | 8 |
| **Total** | **107** |

CI checks: `python3 tools/ci/run_all.py` (structure, secrets, version, R1-R22 rakes) and
`python3 tools/ci/check_rakes.py --selftest` (22/22 caught bad fixtures) both pass.
Release workflow: `esptool merge_bin` at address `0x0`, `esptool image_info` on all artifacts,
app size vs slot validation (0x3f0000).

## Implemented Components

### Scheduler (`deye_core/scheduler/`)
- Deterministic `tick(now_ms)` / `process_requests(now_ms)` interface; no OS threading, mutexes or `std::chrono`
- Priority-based request queue (`SchedulerError` enum returns, no exceptions)
- Per-request `interval_ms` / `next_request_ms` (adapted from v1.7.x `ScheduledRequest`; `0` = one-shot)
- Request cancel / cancel-all; statistics (success rate, average execution time)
- `Request` / `RequestResult` state transitions with explicit `now_ms` timestamps

### Store (`deye_core/store/`)
- `RegisterValue` with `Quality`, typed `get_value<T>()`, `to_string()`
- `Store` register map and `StoreSnapshot` create/restore
- Per-address value history: `add_register_value()`, `get_history()`, `get_history_size()`,
  `clear_history()`, `kMaxHistoryEntries = 10` (adapted from v1.7.x `Store::add` / `get_all`)

### Link (`deye_core/link/`)
- `LinkFsm` C-style callback interface with states `Disconnected`, `Connecting`, `Quiet`,
  `Connected`, `Degraded`, `Cooldown`, `Reconnect`, `Error`; time-driven `tick(now_ms)`
  (adapted from v1.7.x `link_fsm`)
- `RetryPolicy` with deterministic jitter + `note_timeout()` / `cooldown_active()`
  (adapted from v1.7.x), `TransportBudget` byte/request limits, `RescanPolicy`
- `LinkFactory::create_link()` returns `LinkCreationResult` (error value, no exceptions);
  only `LinkType::SolarmanV5` is implemented, `ModbusRTU` and `BleWible` return `NotImplemented`
- `ILink` / `SolarmanV5Link` with structural V5 request builder and response parser,
  transport budget guard and `RequestResult` reporting

### Modbus, Survey, Config (adapted from v1.7.x, PR #13–#16)
- `deye_core/modbus/`: `types.hpp` (`Result`, `ClockMs`), read-only `build_read_holding` (FC03),
  `parse_read_holding`, `crc16` (poly 0xA001). No write functions (AGENTS.md R22).
- `deye_services/survey/`: `RegisterScanner` with `ScanConfig`, `ScanProgress`,
  batch scanning via `ILink` + Solarman V5 + Modbus FC03; only explicit `start()` (AGENTS.md §4.7).
- `deye_config/`: `IConfigStore` interface + `InMemoryConfigStore` (pure C++17, no ESP-IDF
  headers, no `std::mutex`, no hardcoded credentials; platform NVS belongs in `deye_hal`).

### Web UI (`deye_web/`, PR #10–#12)
- Ukrainian-language interface embedded in firmware via `EMBED_FILES` (no filesystem partition)
- Port **8765**; `esp_http_server` + WebSocket; vanilla JS, custom CSS
- Sections: Огляд, Шлюз, Локальна мережа, Віддалений доступ, Система (13 pages)
- Tailscale/MicroLink, MQTT, RS485 are empty stub pages on the current board (AGENTS.md §2.6)
- GET requests are side-effect free; register scan only via explicit command (AGENTS.md §4.7)
- OTA via web UI: owner uploads `.bin` from GitHub Releases; binaries are not stored in the repo

### Transport (`deye_core/transport/`)
- `TransportFactory` placeholder (returns `nullptr` for SolarmanV5 and ModbusRTU)

### LSWS Simulator (`sim/lsw5_simulator.*`)
- `start()` / `stop()` / `is_running()` state, scenario replay, frame counters
- `memcpy`-based safe field accessors for ASan/UBSan, overflow protection (max 65535-byte frame),
  scenario name validation (1-100 chars), nullptr-safe access
- Destructor detaches callbacks before final `stop()` to avoid use-after-free in test fixtures

## Next Steps

1. Validate ESP-IDF firmware build after PR #10–#16 on `devos` (`idf.py build`) or via
   GitHub Actions `release.yml`
2. Connect `deye_config` to platform NVS in `deye_hal` (password storage without defaults,
   AGENTS.md §2.8) and wire `deye_web` auth to it
3. Wire `deye_services/survey/RegisterScanner` to `deye_web` manual register-scan endpoint
4. Implement `IStream` / `deye_hal` TCP transport and connect `SolarmanV5Link::send_frame()`
5. Validate OTA on device and perform physical hardware validation with the owner

## Known Issues / Limitations

- `SolarmanV5Link` frame build/parse is structural only: the current CRC is a simple checksum stub
  and does not decode Modbus register values. It is not ready for live inverter communication.
- `TransportFactory` is a placeholder returning `nullptr`.
- `cancel_all_requests()` marks requests cancelled with timestamp `0` because the core has no clock source;
  HAL should supply a timestamp if cancellation latency is needed.
- No hardware validation has been performed; no flash, no Modbus writes, no MQTT/BLE/RS485 code
  on the current board.
- ESP-IDF firmware build (`idf.py build`) and OTA have not been validated after PR #10–#16
  (web UI and v1.7.x adaptations). Host tests and CI checks pass.
- `deye_config` currently provides only `InMemoryConfigStore`; platform NVS persistence
  (including password storage without hardcoded defaults) is not yet implemented.
- `tools/ci/check_secrets.py` skips `tools/ci/selftest.py` because the self-test embeds synthetic
  secret-like literals; CI checks accept an optional root path argument for self-testing.

## Technical Decisions

- No OS threading, mutexes or chrono in `deye_core`; HAL drives `tick(now_ms)` in a single-threaded context
- Error-value returns (`SchedulerError`, `LinkCreationResult`, `bool` on frame hot path) instead of exceptions
- C-style function pointers/callbacks for link events; no RTTI in core or simulator
- Per-source hardened flags in `tests/host/CMakeLists.txt` so GTest can still use exceptions/RTTI
- Deterministic jitter in `RetryPolicy` (no `<random>`)

## Сервер сборки и стандарт релиза

### Сервер разработки (devos)

- Хостнейм: `devos`, порт `22`, пользователь `root`, аутентификация по SSH-ключу (пароль не нужен; IP и параметры доступа хранятся у владельца и в памяти агента, не в репозитории — см. `AGENTS.md` §7)
- ОС: Debian GNU/Linux 13 (trixie), ядро `6.12.121+deb13-amd64 x86_64`
- Инструменты: `git 2.47.3`, `cmake 3.31.6`, `ninja 1.12.1`, `docker 29.10.2`, `pio /usr/local/bin/pio`, ESP-IDF v6.3 (`/opt/esp-idf`, `idf.py /opt/esp-idf/tools/idf.py`)
- **По возможности всю разработку и компиляцию ведём на этом сервере.**

### Стандартリリース (каждая сборка v3.x.x-dev.x / v3.x.x-rc.x)

Все скомпилированные бинарники и артефакты выкладываются в GitHub Release `Ponamarenko/deye-hub-v3` с набором ассетов:

- `bootloader.bin` — загрузчик (адрес загрузки по `partitions.csv`)
- `deye-hub-v3-<версия>-devos-full.bin` — полный образ прошивки (адрес `0x0`), собран на сервере `devos`
- `deye-hub-v3-<версия>-src.tar.gz` — архив исходного кода (`git archive HEAD`)
- `FLASH_RU.md` — инструкция по прошивке (русский)
- `partition-table.bin` — таблица разделов (адрес по `partitions.csv`)
- `RELEASE_NOTES_RU.md` — примечания к выпуску (русский) с матрицей «проверено / не проверено»
- `USB_RECOVERY.zip` — архив для восстановления через USB, внутри:
  - `USB_RECOVERY/bootloader.bin`
  - `USB_RECOVERY/firmware.bin` (то же, что `deye-hub-v3-<версия>-devos-full.bin`)
  - `USB_RECOVERY/partitions.bin` (то же, что `partition-table.bin`)

Обязательно: `SHA256SUMS.txt` с контрольными суммами всех файлов, `esptool image_info` пройден для всех загрузочных образов (ESP32-S3, Flash mode DIO, 40/80 MHz, Checksum valid, Validation hash valid), версия совпадает с `version.txt` и тегом `v3.*`.

### Правила работы (из AGENTS.md §2)

1. Весь ход работы, выводы, результаты, планы на будущее синхронизируются в `Ponamarenko/deye-hub-v3` (коммиты, PR,リリース, `docs/PROJECT_HANDOFF.md`).
2. Релизы создаются только workflow `release.yml` из тега `v3.*` — не вручную из CLI.
3. Не пушить в `main` напрямую — только PR из ветки `feat/…` / `fix/…` с зелёным CI, после приёмки владельца «принято».
4. Версия живёт только в `version.txt`; тег совпадает с ней.
5. `firmware/partitions.csv` и flash-режим (`dio`, 40 МГц) не меняются.
6. Прошивка предварительная (pre-release), приёмка на железе не выполнена — как указано в `RELEASE_NOTES_RU.md`.

## Work Log

- **2026-12-29** — Web UI (PR #9–#12) and v1.7.x adaptations (PR #13–#16) merged into `main`
  (`08add9d` → `83c5142`), all with owner «принято»:
  * PR #9: `AGENTS.md` §2.1–2.2, §2.6 updated — OTA via web UI allowed; Tailscale/MQTT/RS485
    permitted only for the new extended board (stub pages only on current board).
  * PR #10: `components/deye_web/` (Ukrainian UI + `esp_http_server` + WebSocket),
    `RegisterValue::to_string()`, `main/main.cpp` integration.
  * PR #11 / #12: web server port changed 80 → 8080 → **8765**.
  * PR #13 (`e41f6ac`): `deye_core/modbus/` (read-only FC03 + CRC16) and
    `deye_services/survey/` (`RegisterScanner`, explicit trigger only).
  * PR #14 (`c9f6a98`): `Store` value history (`add_register_value`, `get_history`,
    `get_history_size`, `clear_history`, limit 10 per address).
  * PR #15 (`a6fccf7`): `Scheduler` per-request intervals; `LinkFsm` Quiet/Degraded/Cooldown/
    Reconnect states + `RetryPolicy::note_timeout()/cooldown_active()`;
    `tests/host/test_link_fsm.cpp` updated for new state transitions.
  * PR #16 (`83c5142`): `components/deye_config/` `IConfigStore` + `InMemoryConfigStore`.
  * Verified on each PR: 13/13 CTest suites pass, `run_all.py` green (structure, secrets,
    version, R1–R22), clean `g++ -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti`
    compilation of new/changed files.
  * Not yet validated: ESP-IDF firmware build after PR #10–#16, OTA on device, physical hardware.

- **2026-12-29** — PR #8 `fix/release-rakes-registers` merged into `main` (commit `57bbb0a`, fast-forward):
  * `tools/ci/check_rakes.py`: full R1-R22 implementation with `--selftest` (22/22 caught bad fixtures)
  * `.github/workflows/release.yml`: `esptool merge_bin` at address `0x0`, `image_info` on all artifacts, app size vs slot validation (0x3f0000)
  * `registers/registers.csv`: `0x0140` marked `unknown` (scale not confirmed)
  * `tests/host/CMakeLists.txt` + `test_register_map.cpp`: fixed path to `registers.csv` via `DEYE_REPO_ROOT`
  * `tools/ci/check_secrets.py`: allows `check_rakes.py` and `selftest.py`
  * Verified: 13/13 host tests pass; `run_all.py` green; `check_rakes.py --selftest` 22/22
  * Not yet validated: ESP-IDF firmware build, physical hardware

- **2026-12-28** — Сборка прошивки на сервере `devos` (root, SSH-ключ, Debian 13 trixie, ESP-IDF v6.3):
  * `git clone https://github.com/Ponamarenko/deye-hub-v3.git` на `/tmp/deye-hub-v3`, ветка `main`, коммит `0605b17`.
  * `idf.py set-target esp32s3` → `idf.py build` прошёл успешно (1168/1168 ninja шагов).
  * Бинарники: `deye_hub_v3.bin` (203 616 байт, SHA-256 `120aad68...`), `bootloader/bootloader.bin` (20 688 байт, SHA-256 `2e4e1aa6...`), `partition_table/partition-table.bin` (3 072 байт, SHA-256 `7f00b6c0...`).
  * `esptool image_info` пройден для обоих загрузочных образов (ESP32-S3, Flash mode DIO, Flash freq 80m, Flash size 4MB, Checksum valid, Validation hash valid). App version: `v3.0.0-dev.1`.
  * Бинарники выгружены на GitHub Release `v3.0.0-dev.1` (Pre-release): `deye-hub-v3-v3.0.0-dev.1-devos-full.bin` (0x0), `bootloader.bin`, `partition-table.bin`, `SHA256SUMS.txt`, `FLASH_RU.md`, `RELEASE_NOTES_RU.md`, `deye-hub-v3-v3.0.0-dev.1-src.tar.gz`.
  * URL релиза: https://github.com/Ponamarenko/deye-hub-v3/releases/tag/v3.0.0-dev.1
  * **Внимание:** сборка и выгрузка ассетов выполнены вручную через CLI, что contradicts `AGENTS.md` §2.1 и §2.3 (образ должен делать только `workflow release.yml` из тега, релизы запускает владелец через workflow). Требуется приёмка владельца.

- **2026-12-27** — M0.4 release candidate on branch `feat/protocol-and-rakes` (commit `2686c0d`),
  not merged to `main` (owner «принято» required):
  * Replaced `AGENTS.md` with owner-provided version; kept current branch `feat/protocol-and-rakes`
    tracking `origin/main`.
  * `components/deye_core/protocol/v5.{hpp,cpp}`: shared Solarman V5 codec ported byte-for-byte
    from `v1.7.5-firmware` (0xA5 start, 0x15 end, ctrl 0x4510/0x1510 LE, 15/14 service bytes,
    checksum sum[1..payload], CRC16 poly 0xA001, seq/SN validation, declared length +/-1
    tolerance); deleted `0xAA 0x55 … 0x0D 0x0A` framing artifacts.
  * `SolarmanV5Link`: real V5 codec + `IByteStream*` (`set_stream`); `send_frame` returns error
    `"No stream connected"` when no stream connected; test added.
  * `sim/lsw5_simulator.cpp`: default scenarios built with real V5 frames via `v5::build_request`
    / `v5::build_response`.
  * `registers/registers.csv` (65 entries, `lp1`): confidence levels, PV3 on `0x71`/`0x72`/`0xBC`,
    `grid_import_total` as single combined entry (`0x4E` low + `0x50` high), explicit scales,
    no auto/heuristic scale markers.
  * `tools/gen_registers.py`: generates `core/generated/registers_gen.h` from CSV (no dynamic
    memory, no ESP-IDF dep).
  * `tests/host/test_register_map.cpp`: rewritten on CSV/fixtures (no duplicates per profile,
    PV3 present, single total import, confidence explicit+known, critical registers confirmed,
    no scale heuristics, store snapshot roundtrip).
  * `tools/ci/check_rakes.py`: R1-R22 CI checks + `tools/ci/fixtures/bad/` bad fixtures +
    `--selftest` proving each rule fails on its bad fixture; wired into `tools/ci/run_all.py`.
  * `check_secrets.py`: skips bad fixtures intentionally containing suspicious literals.
  * `.github/workflows/release.yml`: `make_latest: false`, `needs: [validate-tag,
    build-release]`, `SHA256SUMS.txt`, `RELEASE_NOTES_RU.md`.
  * ESP-IDF test firmware skeleton: root `CMakeLists.txt` (ESP-IDF project.cmake), `main/`,
    `components/{deye_core,deye_hal,deye_services}` `CMakeLists.txt` with per-source hardened
    flags (`-Wall -Wextra -Werror -fno-exceptions -fno-rtti`), `version.txt` = `v3.0.0-dev.1`.
  * Updated `docs/PROJECT_HANDOFF.md`.
  * Verified: 13/13 host tests (107 GTest cases, ASan/UBSan) pass; `run_all.py`,
    `selftest.py`, `check_rakes.py --selftest` all green.
  * Branch pushed to `origin/feat/protocol-and-rakes`; PR to `main` opened; awaiting owner
    «принято» before merge.

- **2026-12-27** — Completed host-verified core and SolarmanV5 link skeleton:
  fixed `RequestResult::execution_time_ms` and `mark_*`/`now_ms` mismatches in `Scheduler`,
  fixed relative include in `solarman_v5_link.hpp`, added `Config`/`Limits` constructors,
  wired `SolarmanV5Link` into `test_survey`, removed `-Werror` warnings across core/sim/tests,
  added per-source `-fno-exceptions -fno-rtti -Wall -Wextra -Werror`,
  fixed simulator `running_` state and destructor callback use-after-free (ASan),
  aligned retry jitter expectations, registered all 13 suites in CTest (107 cases, ASan/UBSan clean),
  and fixed CI check self-testing (`tools/ci/run_all.py`, `tools/ci/selftest.py` green).
- **2026-12-27** — Published `Ponamarenko/deye-hub-v3` and merged PR #1
  (`4cb567e`) into `main`; fixed broken YAML in `.github/workflows/release.yml`
  (unindented heredoc block) via `fix/release-workflow` PR: release workflow now validates
  tag/version, runs CI checks and hardened host tests before publishing a source archive
  pre-release (no firmware image until M1).
- **2026-12-27** — Fixed invalid `${{ contains(VERSION, '-') }}` expression in `release.yml`
  (`VERSION` is a shell variable, not a GitHub context) via `fix/release-expression`;
  switched `is_pre_release` detection to shell condition, bumped `actions/setup-python@v5`,
  validated both workflows with `actionlint` (0 issues).
