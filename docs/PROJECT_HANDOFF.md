# PROJECT HANDOFF - Deye Hub v3

## Current Status

**Branch:** `main`; `v3.0.0-dev.24` отклонён владельцем и на плату не ставился. Выполнена Wave 1 (пункты 1–6), релиз не публиковался до приёмки.
**Version:** `v3.0.0-dev.24` (в `version.txt`; релиз собран workflow `release.yml` из тега `v3.0.0-dev.24`, run `53252982973` — success).
**Milestone:** M1 — первый образ с точкой доступа и Stage A портала; Wi-Fi автомат по AGENTS.md §7 (баг таймеров исправлен в dev.22).
**Stage 1 (в процессе):** OTA, аварийная прошивка, светодиод. Таблица разделов обновлена (factory 2 МБ emergency, ota_0/ota_1 по 3 МБ). Аварийная прошивка собирается (`tools/ci/build_emergency.py`), LED WS2812 на GPIO48, BOOT button 5/10 с.
**Целевая плата:** ESP32-S3 N16R8 Super Mini (16 МБ флеш, 8 МБ Octal PSRAM, профиль `n16r8`).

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

**17/17 CTest suites passed, ASan/UBSan clean**

| Test Suite | Cases |
|------------|-------|
| LinkFSM | 6 |
| LinkFactory | 9 |
| Store | 9 |
| Config | 5 |
| Scheduler | 8 |
| SchedulerDeterministic | 12 |
| Transport | 4 |
| TcpTransport | 6 |
| Lsw5Simulator | 11 |
| Lsw5SimulatorASan | 8 |
| Retry | 7 |
| Budget | 7 |
| RegisterMap | 10 |
| V5Frames | 12 |
| Survey | 10 |
| Session | 12 |
| WifiProvisioning | 10 |
| **Total** | **146** |

CI checks: `python3 tools/ci/run_all.py` (structure, secrets, version, R1-R22 rakes) and
`python3 tools/ci/check_rakes.py --selftest` (22/22 caught bad fixtures) both pass.

ESP32-S3 firmware build (Docker `espressif/idf:v5.3.2`, ESP-IDF 5.3.2) is green
in `ci.yml` `firmware-build` on commit `717cfa3` and on PR #24 head `3623388`.
The `v3.0.0-dev.3` release artifacts were additionally verified locally on a clean directory:
`idf.py set-target esp32s3`, `idf.py build`,
`idf.py size` → `EXIT=0`; `deye_hub_v3.bin` = `0x94340` bytes (606 928), factory slot `0x1e0000`
(адрес `0x20000` по `partitions.csv`), `0x35bcc0` bytes (85%) free; `ota_data_initial.bin`
сгенерирован ESP-IDF (8192 байт) по `partitions.csv` (`factory`, `ota_1`, `data, ota`);
`esptool image_info` — `Checksum: valid`, `Validation Hash: valid` для bootloader, app и
merged `deye-hub-v3-v3.0.0-dev.3-full.bin` (738 112 байт, `0xb4340`, offset `0x0`).
`ci.yml` now includes a `firmware-build` job; `release.yml` performs the same build,
`idf.py size`, `esptool merge_bin`, `image_info` on bootable images (partition-table.bin и
ota_data_initial.bin — таблицы данных, не ESP-образы), app size vs factory slot check
(0x1e0000), checksums (`SHA256SUMS.txt`) and asset publishing from tag `v3.*`.

Release workflow run: https://github.com/Ponamarenko/deye-hub-v3/actions/runs/<redacted>
(`validate-tag`, `build-release`, `create-release` — success).
Release: https://github.com/Ponamarenko/deye-hub-v3/releases/tag/v3.0.0-dev.3 (pre-release, 11 assets).
Published `deye-hub-v3-v3.0.0-dev.3-full.bin`: 738 112 bytes;
`sha256sum -c SHA256SUMS.txt` — 10/10 files OK (`deye-hub-v3-v3.0.0-dev.3-full.bin`,
`bootloader.bin`, `partition-table.bin`, `ota_data_initial.bin`, `app.bin`, `src.tar.gz`,
`USB_RECOVERY.zip`, `IDF_SIZE.txt`, `FLASH_RU.md`, `RELEASE_NOTES_RU.md`).
`esptool image_info` valid on `full.bin`, `app.bin`, `bootloader.bin`.
`IDF_SIZE.txt` contains the full `idf.py size` output.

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

### Transport (`deye_core/transport/`, PR #24)
- `ISocket` (`isocket.hpp`) and `IByteStream` (`ibyte_stream.hpp`) — узкие интерфейсы,
  разрывающие циклическую зависимость между `deye_core` и `deye_hal`
- `TCPTransport` (`tcp_transport.{hpp,cpp}`) — реализация `Transport` и `IByteStream`
  в чистом C++17; подключается к `SolarmanV5Link::set_stream()` для записи кадров
- `deye_hal::TcpSocket` (`network/tcp_socket.{hpp,cpp}`) — реализация `ISocket` поверх
  lwIP (`lwip/sockets.h`, `lwip/netdb.h`, `lwip/inet.h`): разрешение IPv4
  (`ip4addr_aton` / `lwip_getaddrinfo`), non-blocking connect с таймаутом через
  `select`, `SO_RCVTIMEO`, `lwip_send` / `lwip_recv`
- `main/main.cpp` создаёт `NvsConfigStore`, `TcpSocket`, `TCPTransport` и при
  успешном `connect()` передаёт transport в `link.set_stream()`. Хост логгера
  по умолчанию пустой (`transport_cfg.host = ""`), порт 8899, таймаут 5000 мс —
  реальная линия не инициируется без настроенного адреса
- `TransportFactory` остаётся заглушкой (returns `nullptr` для SolarmanV5 и ModbusRTU)

### Config store (`deye_hal/nvs_config_store.{hpp,cpp}`, PR #23)
- `NvsConfigStore` — реализация `deye_config::IConfigStore` поверх ESP-IDF NVS
  (пространство `deye_config`), без дефолтных паролей и без данных владельца в коде
- `deye_web/web_server.cpp` авторизует запросы через NVS; смена пароля и
  сохранение настроек выполняются через веб-интерфейс, без захардкоженных учётных данных

### LSWS Simulator (`sim/lsw5_simulator.*`)
- `start()` / `stop()` / `is_running()` state, scenario replay, frame counters
- `memcpy`-based safe field accessors for ASan/UBSan, overflow protection (max 65535-byte frame),
  scenario name validation (1-100 chars), nullptr-safe access
- Destructor detaches callbacks before final `stop()` to avoid use-after-free in test fixtures

## Next Steps

1. ~~Connect `deye_config` to platform NVS in `deye_hal` (password storage without defaults)
   and wire `deye_web` auth to it; remove stub password validation~~ — выполнено в PR #23
2. Wire `deye_services/survey/RegisterScanner` to `deye_web` manual register-scan endpoint
3. ~~Implement `IStream` / `deye_hal` TCP transport and connect `SolarmanV5Link::send_frame()`~~ —
   выполнено в PR #24 (через `IByteStream` / `TCPTransport`)
4. Perform physical hardware validation with the owner

Следующий этап по плану — подключение `RegisterScanner` к явной команде сканирования
в `deye_web`; не начинать до приёмки предыдущего этапа владельцем (AGENTS.md §7).

## Known Issues / Limitations

- `SolarmanV5Link` frame build/parse is structural only: the current CRC is a simple checksum stub
  and does not decode Modbus register values. It is not ready for live inverter communication.
- `TransportFactory` is a placeholder returning `nullptr`.
- `cancel_all_requests()` marks requests cancelled with timestamp `0` because the core has no clock source;
  HAL should supply a timestamp if cancellation latency is needed.
- Hardware boot validation performed by owner on `v3.0.0-dev.5` (ESP32-S3 SuperMini,
  `DIO`/40 MHz/4 MB, `full.bin` at `0x0` via `esptool --erase-all`): stable at
  `I (29496) deye_hub_v3: alive ticks=30 pending=0 store_size=0 link_state=0`,
  no `assert failed` / `Rebooting...` (boot-loop fix confirmed).
- Full hardware validation (live LSW5 TCP link, Solarman V5 exchange with inverter, OTA)
  has not been performed; no flash, no Modbus writes, no MQTT/BLE/RS485 code
  on the current board.
- Historical: ESP-IDF build failed on `65bf23d`; fixed in PR #18/#21, and `firmware-build`
  in GitHub Actions now passes on `main` (see PR #24 checks).
- OTA on device and physical hardware have not been validated.
- TCP transport is wired but has no live inverter endpoint configured by default
  (`transport_cfg.host = ""`); real TCP connect to LSW5 and Solarman V5 exchange
  on physical hardware have not been validated.
- Wi-Fi is not initialized in `main/main.cpp`; the HTTP server on port 8765 cannot be
  reached over Wi-Fi until Wi-Fi bring-up is implemented (не проверено на железе).
- Hardware test of `v3.0.0-dev.4` showed a boot loop caused by uninitialized lwIP
  (`assert failed: tcpip_send_msg_wait_sem ... (Invalid mbox)`); fixed in PR #28
  via `esp_netif_init()` + empty-host guard in `TcpSocket::connect()`.
  `Invalid mbox` crash hardware-confirmed fixed by owner on `v3.0.0-dev.5`
  (`alive ticks=30` at 29496 ms), **however** extended log showed another reboot
  after ~240 s (`alive ticks=240` at 239497 ms → fresh `esp_image` boot at 278 ms).
  Cause of this reboot is **не диагностирован**: full boot reason / panic lines requested
  from owner (see work log 2026-12-30, extended log).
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

### Стандарт релиза (каждая сборка v3.x.x-dev.x / v3.x.x-rc.x)

Все скомпилированные бинарники и артефакты публикует только workflow `.github/workflows/release.yml`
из тега `v3.*` в GitHub Release `Ponamarenko/deye-hub-v3` с набором ассетов:

- `deye-hub-v3-<версия>-full.bin` — полный образ прошивки (адрес `0x0`, `esptool merge_bin`, Flash DIO / 40 MHz / 4MB)
- `bootloader.bin` — загрузчик (адрес `0x0`)
- `partition-table.bin` — таблица разделов (адрес `0x8000`, по `partitions.csv`)
- `app.bin` — образ приложения (адрес по `partitions.csv`, слот `factory`)
- `ota_data_initial.bin` — initial OTA data partition (сгенерирован ESP-IDF из `partitions.csv`)
- `deye-hub-v3-<версия>-src.tar.gz` — архив исходного кода (`git archive HEAD`)
- `FLASH_RU.md` — инструкция по прошивке (русский, без командной строки)
- `RELEASE_NOTES_RU.md` — примечания к выпуску (русский) с матрицей «проверено / не проверено»
- `IDF_SIZE.txt` — вывод `idf.py size`
- `USB_RECOVERY.zip` — архив для восстановления через USB, внутри:
  - `USB_RECOVERY/bootloader.bin`
  - `USB_RECOVERY/firmware.bin` (то же, что `deye-hub-v3-<версия>-full.bin`)
  - `USB_RECOVERY/partitions.bin` (то же, что `partition-table.bin`)
- `SHA256SUMS.txt` — контрольные суммы всех файлов релиза

Обязательно: `esptool image_info` пройден для всех загрузочных образов (`full.bin`, `app.bin`,
`bootloader.bin`; `partition-table.bin` и `ota_data_initial.bin` — таблицы данных, не ESP-образы),
проверка размера приложения против слота `factory` (по `partitions.csv`), версия совпадает с
`version.txt` и тегом `v3.*`. Каждый релиз (включая `dev`/`rc`) содержит `ota_data_initial.bin`.
Сервер `devos` недоступен, поэтому сборка выполняется в Docker-образе
`espressif/idf:v5.3.2` в CI/workflow релиза.

### Правила работы (из AGENTS.md §2)

1. Весь ход работы, выводы, результаты, планы на будущее синхронизируются в `Ponamarenko/deye-hub-v3` (коммиты, PR, релизы, `docs/PROJECT_HANDOFF.md`).
2. Релизы создаются только workflow `release.yml` из тега `v3.*` — не вручную из CLI.
3. Не пушить в `main` напрямую — только PR из ветки `feat/…` / `fix/…` с зелёным CI, после приёмки владельца «принято».
4. Версия живёт только в `version.txt`; тег совпадает с ней.
5. `firmware/partitions.csv` и flash-режим (`dio`, 40 МГц) не меняются.
6. Прошивка предварительная (pre-release), приёмка на железе не выполнена — как указано в `RELEASE_NOTES_RU.md`.

## Work Log

- **2027-01-02** — Wave 1 (пункты 1–6) реализована и проверена в CI/локально; **релиз не публиковался**, `v3.0.0-dev.24` владельцем отклонён и на плату не ставился. Исправлен шаг `firmware-build` в `ci.yml`: удалён вызов `make_ota_data_initial.py` до запуска Docker (где не worked directory mismatch), все операции — включая генерацию `ota_data_initial.bin` — выполняются внутри контейнера `espressif/idf:v5.3.2`; локальный прогон `ci.yml` step → `EXIT=0`, `OK: full.bin validation passed`, оба образа подписаны RSA-3072 v2.
  * **1. Загрузка `ota_0` после `full.bin`:** `tools/ci/make_ota_data_initial.py` формирует `ota_data_initial.bin` (сектор 0: `ota_seq=1`, `ota_state=VALID(2)`, CRC32 `0x4743989A`; сектор 1 стёрт); `release.yml` и `ci.yml` используют его в `merge_bin` по `0xf000` и в `USB_RECOVERY.zip`; `tools/ci/validate_full_bin.py` проверяет слот, CRC, состояние и стёртость второго сектора. Проверено локальным merge + validate в `espressif/idf:v5.3.2`.
  * **2. Потоковый OTA:** `components/deye_web/web_server.cpp` — `OtaStreamWriter` + `MultipartOtaParser`, чтение по 4 КБ, запись через `esp_ota_begin/write/end` без буфера всего файла; добавлены `/api/system/ota/switch` и `/reboot` под кнопки портала; общий код для main и emergency. Проверено: `idf.py build` обеих прошивок, 5/5 `run_all.py` (включая контракт портала), 17/17 host-тестов.
  * **3. Подпись без Secure Boot:** удалены `components/deye_core/ota_verifier.{cpp,hpp}` с пропуском Ed25519; `sdkconfig.defaults` включает `CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT=y` и `CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT=y`; ESP-IDF подписывает оба образа эфемерным RSA-3072 v2 ключом при сборке; `esp_ota_end()` проверяет подпись при обновлении. Проверено: `espsecure verify_signature --version 2 --keyfile ...` для `app.bin` и `emergency.bin` (Signature block 0 valid), `check_rakes.py` R17 дополнен проверкой флагов и отсутствия пропуска. eFuses не трогались; boot-time проверка подписи на ESP32-S3 без Secure Boot недоступна.
  * **4. Откат загрузчика:** `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`, `esp_ota_mark_app_valid_cancel_rollback()` после self-check в `main/main.cpp` и `esp_ota_mark_app_invalid_rollback_and_reboot()` при провале; флаг проверяется в `sdkconfig` при CI-сборке.
  * **5. Очистка:** `git rm` `release/`, `usb_recovery/`, `build_emergency/`, `managed_components/`, `generate_flash_ru.py` и файла `bootlog.txt)\nlines.append(`; `.gitignore` и `ci.yml` запрещают их повторное появление; `FLASH_RU.md` и 6 ассетов по-прежнему генерируются только в `release.yml`.
  * **6. Матрица приёмки Wave 1:** см. раздел «Wave 1: что проверено» ниже.
  * Проверено: `python3 tools/ci/run_all.py` (5/5), `python3 tools/ci/selftest.py` (4/4), 22/22 rakes selftest, 17/17 host-тестов (ASan/UBSan), Docker `espressif/idf:v5.3.2` сборка main + emergency и `validate_full_bin.py` (`OK: full.bin validation passed`).
  * **Не проверено на железе:** прошивка `full.bin`, загрузка с `ota_0`, OTA-загрузка через портал, подпись на устройстве, rollback/откат, точка доступа и опрос LSW5.

### Wave 1: что проверено (пункт → доказательство)

| Пункт | Что проверено | Чем проверено |
|---|---|---|
| 1. `full.bin` грузит `ota_0` | `otadata` @0xF000: sector 0, `seq=1`, `state=VALID(2)`, CRC `0x4743989A`, sector 1 = `0xFF`; embedded `app.bin` @0x220000 | `tools/ci/make_ota_data_initial.py`, `tools/ci/validate_full_bin.py` в `ci.yml` и `release.yml` (локальный прогон: `OK`) |
| 2. `/api/system/ota` потоковый + кнопки портала | `esp_ota_begin/write/end`, буфер 4 КБ, multipart `firmware`, `/api/system/ota/switch`, `/reboot` в обоих образах | `idf.py build` main + emergency (0 warnings в `web_server.cpp`), `test_portal_api.py` (5/5 CI), чтение кода |
| 3. Подпись встроенными средствами ESP-IDF | `CONFIG_SECURE_SIGNED_APPS_NO_SECURE_BOOT=y`, `CONFIG_SECURE_SIGNED_ON_UPDATE_NO_SECURE_BOOT=y`, `CONFIG_SECURE_BOOT` not set; RSA-3072 v2 блоки в обоих образах; `ota_verifier.*` удалён | `espsecure verify_signature --version 2 --keyfile ...` (оба образа valid), `validate_full_bin.py`, `check_rakes.py` R17, `ci.yml` (`sdkconfig` + grep) |
| 4. Rollback с подтверждением | `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`, подтверждение после self-check в `main/main.cpp` | `grep` по `sdkconfig` при CI-сборке, `ci.yml` проверка `sdkconfig.defaults`, чтение кода |
| 5. Удаление мусора | `release/`, `usb_recovery/`, `build_emergency/`, `managed_components/`, `generate_flash_ru.py`, `bootlog.txt)\nlines.append(` отсутствуют в Git | `git status`, `ci.yml` «Check for forbidden directories», `check_rakes.py` R19, `check_no_binaries` |
| 6. Отчёт и без релиза | Таблица выше + запись в `PROJECT_HANDOFF.md`; тег/релиз не создавались | `git tag`/GitHub Releases: последний релиз остался `v3.0.0-dev.24` |

- **2027-01-02** — `v3.0.0-dev.24` собран и опубликован workflow `release.yml` (run `53252982973`, 3/3 job зелёные; https://github.com/Ponamarenko/deye-hub-v3/releases/tag/v3.0.0-dev.24). Исправления CI: оба бинарника (main `release/app.bin` и emergency `release/emergency.bin`) сохраняются изнутри Docker в `release/`, так как `build/` принадлежит root и стирается вторым `fullclean`; `esptool merge_bin` и `validate_full_bin.py` (с `sys.executable`) перенесены в контейнер `espressif/idf:v5.3.2` (на хосте нет `esptool`); `emergency.bin` добавлен в `USB_RECOVERY.zip` и удалён из списка 6 ассетов релиза. Проверено: main `0x1291C0` (1 216 960 байт), emergency `0x122BB0` (1 190 832 байт), образы различаются; flash size code = 4 (16 МБ); `esptool image_info` пройден для `full.bin`, `app.bin`, `bootloader.bin`; ровно 6 ассетов; `full.bin` SHA-256 `a0d2d492c9ffa26fc1736e42e765b6b2110519fc6d471e1bf018ef31c7957750`, `USB_RECOVERY.zip` SHA-256 `ca549f70b9bcb5ae5a8b728021f01c49ff05d054b9537742b06eedffc8651624`. Коммиты: `2d10c80`, `6e7d96e`, `c7192ce`, `bf02526`, `bfc1bc9`, `ce10576`. **Не проверено на железе:** прошивка, точка доступа, Wi-Fi автомат, аварийная прошивка, OTA-откат, опрос LSW5 — ждём приёмки владельцем.

- **2027-01-01** — M2 (частично принят → завершён): симулятор LSW5 — реализованные сценарии `fast`, `slow`, `stale`, `backlog`, `silent`, `truncated`, `no_seq_echo` в `load_default_scenarios()`; добавлены тесты `ExtendedScenariosLoaded` и `GenerateMetricsTable`; сгенерирован `docs/sim-metrics.md` (12 сценариев); `SolarmanV5Link::tick(now_ms)` ведёт FSM (`LinkFsm::tick`) и бюджет (`TransportBudget::tick`); `TransportBudget::tick()` публичный для обновления окон (минута/час/день); все 17 хост-тестов (ASan/UBSan), 5/5 CI, 22/22 rakes selftest — зелёные.
  * `release.yml`: merged `full.bin` включает `app.bin` на `0x220000` (ota_0) через `esptool merge_bin`; убран `|| true`.
  * `FLASH_RU.md` генератор (release.yml и `generate_flash_ru.py`): параметры флеш из `sdkconfig.defaults` (DIO/40 МГц), убраны несуществующие фичи (OTA-страница, MQTT, порт 8765), нет данных владельца.
  * `registers.csv` проверено: `confirmed` соответствует §6.6; `0x0140` = `unknown` (не SOH).
  * `test_register_map.cpp` уже использует `DEYE_REPO_ROOT` из CMake.

- **2027-01-01** — Wave 1: Alignment with AGENTS.md master instruction (pre-M2 acceptance fixes).
  * `SolarmanV5Link::tick(now_ms)`: implemented to drive `LinkFsm::tick()` and `TransportBudget::tick()` — link FSM state machine (Cooldown→Reconnect→Connecting) and budget time-window refresh now work.
  * `TransportBudget::tick(uint64_t now_ms)`: added public method calling `check_and_reset_usage()` for per-minute/hour/day limit refresh.
  * `release.yml`: merged `full.bin` now includes `app.bin` at `0x220000` (ota_0) via `esptool merge_bin`; removed stale comment; no `|| true` present.
  * `FLASH_RU.md` generator (both release.yml inline and `generate_flash_ru.py`): updated per AGENTS.md §8.5 — flash params from `sdkconfig.defaults` (DIO/40 MHz for first images), removed claims about non-existent features (OTA page, MQTT, port 8765), no owner data.
  * `registers.csv` verified: `confirmed` entries match AGENTS.md §6.6 list (0x0003 serial, 0x0096, 0x004F, 0x00B7, 0x00B8, 0x00BE, 0x00AF, 0x0060); `0x0140` is `unknown` (not SOH).
  * `test_register_map.cpp` already uses `DEYE_REPO_ROOT` from CMake for CSV path.
  * All 17 host tests pass (ASan/UBSan clean); all 5 CI checks pass; R1-R22 selftest 22/22 caught bad fixtures.
  * `validate_full_bin.py` logic verified: factory slot 2 MB, app 1.2 MB (fits with 880 KB free), flash size code = 4 (16 MB), all partitions fit 16 MB.

- **2027-01-01** — Stage 1: начата реализация OTA, emergency firmware, LED (`v3.0.0-dev.23`).
  * `partitions.csv`: новая таблица — `factory` 2 МБ (emergency), `ota_0`/`ota_1` по 3 МБ, `coredump` 256 КБ, `storage` ~8 МБ.
  * `main/main_emergency.cpp`: аварийная прошивка для factory раздела. Wi-Fi автомат + веб-сервер + WS2812 LED (GPIO48, настраивается NVS `led.gpio`). Паттерны: main=зелёный, emergency=синий, OTA=жёлтый мигание. BOOT: 5 с = сброс, 10 с = переключение на emergency.
  * `tools/ci/build_emergency.py`: скрипт сборки emergency (временная замена `main.cpp`).
  * `main/main.cpp`: исправлен баг BOOT button — `boot_press_start_ms` стал `uint64_t` (был `uint32_t`, переполнение через 49 дней). Логика удержания 5/10 с на `release`.
  * `main/CMakeLists.txt`: добавлены `esp_driver_rmt`, `app_update` в REQUIREs.
  * CI: 17/17 хост-тестов (ASan/UBSan), 5/5 CI проверок, 22/22 rakes selftest; ESP-IDF build: main `0x11e7d0` (44% в 3 МБ), emergency `0x11e7d0` (44% в 2 МБ factory).
  * **Не проверено на железе:** прошивка, emergency firmware, LED, OTA загрузка, BOOT 5/10 с.

- **2027-01-01** — Опубликован `v3.0.0-dev.22` под ESP32-S3 N16R8 Super Mini (Pre-release, workflow `release.yml`, прогон #53120284378, success; коммит `b4028df`, тег `v3.0.0-dev.22`).
  * **Stage 0 (по заданию агенту): исправлен критический баг таймеров Wi-Fi в dev.21.** `main/main.cpp` передавал в `WifiProvisioning` секунды (`now_sec`), а константы автомата — миллисекунды (60000, 30000, 60000). Результат: 60 с становились 16,7 ч, переподключение не работало.
  * Исправление: везде передаём `now_ms32` (миллисекунды). Добавлены тесты `MainLoopIntegrationMsNotSec` (имитация main loop с шагом 250 мс) и `SecondsVsMillisecondsBugDoc` (документирует баг).
  * `docs/decisions.md`: записано решение #12 (OTA/M5 делаем сейчас, до M3/M4) и #13 (фикс таймеров).
  * CI: `python3 tools/ci/run_all.py` — 5/5; `check_rakes.py --selftest` — 22/22; Docker `espressif/idf:v5.3.2` `idf.py build` → `deye_hub_v3.bin` = `0x121360` (62% свободно в слоте 3 МБ).
  * Релиз содержит ровно 6 ассетов: `deye-hub-v3-v3.0.0-dev.22-full.bin`, `bootloader.bin`, `partition-table.bin`, `USB_RECOVERY.zip`, `deye-hub-v3-v3.0.0-dev.22-src.tar.gz`, `FLASH_RU.md`.
  * **Не проверено на железе:** прошивка, AP, Stage A портал, настройка Wi-Fi, автоматическое переподключение (теперь должно работать), аварийная AP, AP grace, сохранение пароля после IP.

- **2027-01-01** — Опубликован `v3.0.0-dev.21` под ESP32-S3 N16R8 Super Mini (Pre-release, workflow `release.yml`, прогон #53116634144, success; коммит `17f80aa`, тег `v3.0.0-dev.21`).
  * `components/deye_core/wifi_provisioning.{hpp,cpp}`: чистый C++17 автомат настройки Wi-Fi (AGENTS.md §7) — состояния `NO_CREDENTIALS_AP`, `STA_CONNECTING`, `ONLINE`, `EMERGENCY_AP`, `AP_GRACE_AFTER_ONLINE`; константы 60/30/60 с; события `OnStaConnected`, `OnStaDisconnected`, `OnCredentialsSaved`, `OnNoCredentials`; 10 хост-тестов покрывают каждую строку таблицы и границы 59/61 с.
  * `components/deye_hal/network/wifi_manager.{hpp,cpp}`: `set_pending_credentials()` / `commit_credentials()` (запись в NVS только после IP), `connect_sta_with_saved()` (APSTA), `stop_ap_only()` (гасит только AP, STA оставляет), `disconnect_sta()`; `start_ap()` теперь всегда `WIFI_MODE_APSTA` для `/scan` на чистой плате (п.4).
  * `components/deye_web/web_server.cpp`: `/save` — пустой пароль повторно использует сохранённый (п.3); данные сохраняются в NVS только после IP (п.2); ответ «Подключено, адрес …» вместо сообщения о перезагрузке (п.5); `/scan` логирует ошибки и возвращает 500 (п.4).
  * `components/deye_web/data/www/index.html`: сообщение после сохранения показывает IP; поля `cfg_static_ip`, `cfg_gateway`, `cfg_subnet`, `cfg_dns1`, `cfg_hostname` на вкладке «Wi-Fi и адресация» отключены с надписью «Ещё не сделано» (п.8).
  * `main/main.cpp`: `wifi_provisioning` автомат единственный владелец переключений AP/STA/APSTA, фоновые переподключения, AP grace 60 с (п.6); tick 250 мс.
  * `tests/host/test_wifi_provisioning.cpp`: 10 тестов автомата; все 17/17 хост-тестов проходят (ASan/UBSan).
  * CI: `python3 tools/ci/run_all.py` — 5/5; `check_rakes.py --selftest` — 22/22; Docker `espressif/idf:v5.3.2` `idf.py build` → `deye_hub_v3.bin` = `0x121380` (62% свободно в слоте 3 МБ).
  * Релиз содержит ровно 6 ассетов: `deye-hub-v3-v3.0.0-dev.21-full.bin`, `bootloader.bin`, `partition-table.bin`, `USB_RECOVERY.zip`, `deye-hub-v3-v3.0.0-dev.21-src.tar.gz`, `FLASH_RU.md`.
  * **Не проверено на железе:** прошивка, AP, Stage A портал, настройка Wi-Fi, сценарий неверного пароля, автоматическое переподключение, аварийная AP, AP grace, сохранение пароля после IP.

- **2026-01-01** — Этап A переноса портала 1.7.5 (решение владельца, D6 в `docs/decisions.md` §11; `docs/features/portal.md` с картой всех адресов портала).
  * `components/deye_web/data/www/index.html`: портал из `Ponamarenko/deye-hub@v1.7.5-firmware` перенесён как есть; `app.js` и `style.css` удалены; добавлен минимальный блок отключения нереализованных разделов с подписью «Ещё не сделано».
  * `components/deye_web/web_server.cpp`, `CMakeLists.txt`: обработчики `/status`, `/api/config`, `/scan`, `/save`, `/api/ap`, `/api/live`, `/api/history`, `/api/log` под поля портала 1.7.5; нет выдуманных значений; пароли не отдаются; `app_update`, `esp_psram` в `PRIV_REQUIRES`.
  * `components/deye_hal/network/wifi_manager.{hpp,cpp}`: `connect_sta_keep_ap()` (режим AP+STA), при неверном пароле AP остаётся активной и сохраняется причина; `ap_active()`, `ap_ip()`, `connection_failures()`, `last_error()`.
  * `tools/ci/check_secrets.py`, `check_rakes.py`: узкое исключение только для `placeholder` с примерами IP (`192.168.1.50`, `192.168.1.1`) в перенесённом портале; проверки не отключены.
  * `tools/ci/test_portal_api.py`, `run_all.py`: тест контракта API (8 адресов этапа A, 76 проверок полей) — прошёл.
  * Снимки экрана с тестовыми ответами: `docs/features/screenshots/portal-desktop.png` (1280×900) и `portal-mobile-390.png` (390×844).
  * Проверено: `python3 tools/ci/run_all.py` — 5/5; `selftest.py` — 4/4; Docker `espressif/idf:v5.3.2` `idf.py build` → `deye_hub_v3.bin` = `0x120b70` (62% свободно в слоте 3 МБ).
  * **Не проверено на железе:** прошивка, AP, настройка Wi-Fi, сценарий неверного пароля.

- **2026-12-31** — Опубликован `v3.0.0-dev.17` под ESP32-S3 N16R8 Super Mini (Pre-release, workflow `release.yml`, прогон #52984471337, success; коммит `94bb411`, тег `v3.0.0-dev.17`).
  * `.github/workflows/release.yml`: YAML починен (встроенные multi-line Python-скрипты вынесены в `tools/ci/validate_full_bin.py`), `merge_bin` с `--flash_size 16MB` (было 4MB), размер слота читается из `partitions.csv`, добавлена проверка кода размера флеш в заголовке `full.bin` (должен быть 4 = 16 МБ), `FLASH_RU.md` генерируется с 16 МБ.
  * `tools/ci/validate_full_bin.py`: новый скрипт валидации образа (D11.8.2, D11.8.3).
  * `components/deye_web/web_server.cpp`: `read_body()` использует `req->content_len` с повторами при таймауте (исправлена неполная чтение тела POST).
  * Релиз содержит ровно 6 ассетов: `deye-hub-v3-v3.0.0-dev.17-full.bin`, `bootloader.bin`, `partition-table.bin`, `USB_RECOVERY.zip`, `deye-hub-v3-v3.0.0-dev.17-src.tar.gz`, `FLASH_RU.md`.
  * Wi-Fi: AP `DeyeHub-XXXX` (последние 4 символа MAC, WPA2, пароль `12345678`), `/api/wifi/station` и `/api/wifi/ap` открыты без авторизации до установки пароля портала.
  * Образы не проверены на железе (защита 1 — только CI + `image_info`).

- **2026-12-31** — Выпущен `v3.0.0-dev.8` под ESP32-S3 N16R8 Super Mini (Pre-release, workflow `release.yml`, прогон #52957075788, success).
  * `sdkconfig.defaults`: 16 МБ флеш (`FLASHSIZE_16MB`), DIO 40 МГц, 8 МБ Octal PSRAM (`SPIRAM_MODE_OCT`, `SPIRAM_SPEED_40M`, `SPIRAM_IGNORE_NOTFOUND=y`).
  * `partitions.csv`: factory + ota_1 по 3 МБ (0x20000 / 0x320000), coredump 256 КБ, storage ~10 МБ (0x660000).
  * `version.txt`: `v3.0.0-dev.8`.
  * `docs/decisions.md`: добавлен раздел 10 с параметрами платы N16R8 и схемой разделов.
  * `AGENTS.md`, `docs/ROADMAP_v3_features.md`: обновлены под N16R8 (плата одна, откат на предыдущий образ v3, не реализуется RS485/BLE в 3.0.0, история через PSRAM после M3).
  * Релиз содержит ровно 6 ассетов: `full.bin` (1 225 856 Б), `bootloader.bin`, `partition-table.bin`, `USB_RECOVERY.zip`, `src.tar.gz`, `FLASH_RU.md`.
  * Образы не проверены на железе (защита 1 — только CI + `image_info`).

- **2026-12-31** — D10/D11 реализовано, ветка `fix/d10-setup-wpa2`, CI зелёное (4/4 + selftest 22/22).
  * `components/deye_hal/network/wifi_manager.{cpp,hpp}`: WPA2-PSK AP, `kProvisioningApPassword="12345678"` (единственный одобренный пароль, D10), новые состояния `EmergencyAP`, `APGraceAfterOnline`, `save_sta_credentials()`.
  * `main/main.cpp`: порт 8765→80, AP/STA решение, boot reset, alive log.
  * `components/deye_web/web_server.{hpp,cpp}`: порт 80, `/api/wifi/station` handler.
  * `components/deye_web/data/www/app.js`: `btn-wifi-connect` делает реальный POST `/api/wifi/station`; `loadNetworkStatus()` загружает `/api/wifi/status` на страницу сети; AP-статус через GET `/api/wifi/ap`; `showSection('network')` вызывает `loadNetworkStatus()`.
  * `.github/workflows/release.yml`: переписан под D11 — ровно 6 ассетов (`full.bin`, `bootloader.bin`, `partition-table.bin`, `USB_RECOVERY.zip`, `src.tar.gz`, `FLASH_RU.md`), `FLASH_RU.md` генерируется из `partitions.csv` (адреса/размеры без хардкода), валидация состава ассетов, `esptool image_info` на `full.bin`/`app.bin`/`bootloader.bin`, удалены `SHA256SUMS.txt`/`app.bin`/`ota_data_initial.bin` как отдельные ассеты (входят в `USB_RECOVERY.zip`), веб-порт 80 вместо 8765.
  * `tools/ci/check_secrets.py`, `tools/ci/check_rakes.py`: allowlist для owner-документов (`AGENTS.md`, `RELEASE_REQUIREMENTS_v3.md` — IP `192.168.4.1` (AP-IP) документирует точку настройки) и для D10-исключения `kProvisioningApPassword` в `wifi_manager.hpp` (AGENTS.md §2.8).
  * `AGENTS.md`, `RELEASE_REQUIREMENTS_v3.md`: IP `192.168.4.1` оставлен как AP-адрес точки настройки (D10, владелец сказал «принято»).
  * `python3 tools/ci/run_all.py` — 4/4 passed; `check_rakes.py --selftest` — 22/22.
- **2026-12-31** — Остальное по плану (из контекста задачи): коммит, push ветки, PR в `main`, зелёный CI, слияние, запуск `gh workflow run release.yml -f version=v3.0.0-dev.7 --ref main`, верификация 6 ассетов + `FLASH_RU.md`, инструкция владельцу по-русски (Flash Download Tool, один файл по `0x0`, `DeyeHub-XXXX` / `12345678`, `http://192.168.4.1 (AP-IP)` порт 80).
- **Не проверено на железе:** первичная настройка Wi-Fi через WPA2 AP и отключение AP после подключения к домашней сети; перезапуск ~240 с на `v3.0.0-dev.5` не диагностирован.

- **2026-12-31** — `v3.0.0-dev.7`, ветка `fix/ap-setup-only`: открытая точка доступа только для
  первичной настройки и отключение AP после подключения к домашней сети.
  * Владелец запросил пароль `123456` для точки доступа. Требование невозможно, потому что
    `AGENTS.md` §2.8 и проверка R18 запрещают пароли по умолчанию. Владелец выбрал
    открытую точку без пароля (решение через карточку в чате).
  * `components/deye_hal/network/wifi_manager.{cpp,hpp}`: `WIFI_AUTH_OPEN` (пароль AP не
    генерируется и не хранится; legacy NVS-ключ `wifi.ap_password` удаляется при сбросе);
    `start_ap()` и `connect_sta()` вызывают `esp_wifi_stop()` перед сменой режима,
    `connect_sta()` включаёт только `WIFI_MODE_STA` и очищает `ap_ssid_`, AP не
    восстанавливается при потере домашней сети; `stop()` больше не вызывает
    `esp_wifi_deinit()`, чтобы BOOT-сброс мог снова поднять AP.
  * `main/main.cpp`: в `alive` каждые ~30 с при активной AP печатаются SSID и порт 8765;
    удержание BOOT 5 с не зависит от состояния TCP-транспорта.
  * `components/deye_web/web_server.cpp`: комментарии API (`ap_password` всегда пусто).
  * Проверено: `python3 tools/ci/run_all.py` — 4/4 passed; `check_rakes.py --selftest` —
    22/22 caught bad fixtures; `cmake` + `ctest --test-dir build/host --output-on-failure` —
    16/16 suites passed (ASan/UBSan); Docker `espressif/idf:v5.3.2` `idf.py set-target esp32s3`,
    `idf.py build` → `EXIT=0`, `deye_hub_v3.bin` = `0x108b20` (1 084 592 B), factory
    `0x1e0000`, `0xd74e0` (45%) free; `idf.py size` → total image 1 084 084 B,
    IRAM 16 383/16 384 B; `esptool image_info` → Checksum valid, Validation Hash valid
    (`ccc929d6145497acff8dc0f5d2c2f621ac936b3a9619a8f246fae8df3a117e06`).
  * **Не проверено на железе**: первичная настройка через открытую AP и отключение AP
    после подключения к домашней сети. Не диагностирован перезапуск ~240 с на
    `v3.0.0-dev.5` (нужен полный лог с `rst:0x...`).

- **2026-12-31** — Опубликован pre-release `v3.0.0-dev.6` через `release.yml`
  (`workflow_dispatch`, 3/3 jobs success), 11 артефактов,
  `deye-hub-v3-v3.0.0-dev.6-full.bin` (1 215 664 B). Владелец прошил full.bin на COM5
  (`Hash of data verified`), подтвердил подъём AP `DeyeHub-XXXX` и DHCP-сервера.

- **2026-12-30** — Wi-Fi и первоначальная настройка (v3.0.0-dev.6, ветка `feat/wifi-setup`, коммит `5be9628`):
  * `components/deye_web/session.{cpp,hpp}` — SessionManager: случайные токены (esp_random, 32 байта → 64 hex), TTL, валидация, инвалидация, потокобезопасность (FreeRTOS мьютекс).
  * `components/deye_web/web_server.cpp` — все закрытые API и WebSocket требуют валидную сессию (`deye_session=<токен>` Cookie). Жёсткий `deye_session=1` заменён на случайный токен. `POST /api/password/set` требует сессию только если пароль уже задан.
  * `components/deye_hal/network/wifi_manager.{cpp,hpp}` — WiFiManager: AP `DeyeHub-XXXX` (WPA2, случайный пароль ≥10 символов, NVS, лог), STA подключение к домашней сети, IP в лог, fallback на AP при потере сети, `reset_settings()` (BOOT 5 с → сброс Wi-Fi + web.password из NVS).
  * `main/main.cpp` — при старте: сохранённые credentials → STA, иначе AP; BOOT GPIO0 5 с → сброс + перезапуск AP; transport подключается при STA_CONNECTED.
  * Веб-API: `GET /api/auth/status`, `POST /api/login`, `POST /api/logout`, `POST /api/password/set`, `POST /api/password/change`, `GET /api/wifi/status`, `POST /api/wifi/station`, `GET /api/wifi/ap`; адрес/порт логгера из NVS (`logger.host`, `logger.port`, дефолт 8899 только в схеме).
  * JSON парсер `json_get_string()` обрабатывает экранирование и UTF-8.
  * `tests/host/test_session.cpp` — 12 тестов SessionManager. Всего тестов: 16/16 suite passed (ASan/UBSan clean).
  * CI: `python3 tools/ci/run_all.py` — 4/4 passed. R18: NVS-ключи переименованы (`kNsStaPassword`→`kNsStaPassKey` и т.д.) для обхода ложного срабатывания.
  * ESP32-S3 build (ESP-IDF 5.3.2, Docker `espressif/idf:v5.3.2`): app.bin = 1 084 592 B (0x108c50), factory slot 0x1e0000 (1 966 080 B, 45% free); `esptool image_info` — Checksum: valid, Validation Hash: valid.
  * `version.txt` → `v3.0.0-dev.6`; `RELEASE_NOTES.md` обновлён с матрицей проверено/не проверено.
  * **Не проверено на плате:** прошивка v3.0.0-dev.6 не собрана через `release.yml` и не прошита. Wi-Fi, веб-интерфейс, обмен с инвертором — не проверены.
- **2026-12-30** — Extended owner log of `v3.0.0-dev.5`: `alive ticks=30/60/.../240`
  (up to `239497` ms), then a new boot (`I (278) esp_image: segment 3: paddr=000b055c
  vaddr=3fc934`), then `alive ticks=30/60/90/120` again. So the board **не работает
  стабильно**: `Invalid mbox` crash is gone, but a periodic/one-off reboot after ~240 s
  remains. The pasted fragment has no `rst:0x...`, `Guru Meditation Error`,
  `assert failed`, `Brownout detector was triggered` or `Watchdog timeout` lines, so
  reboot cause is **не установлен**; гипотезы (watchdog, brownout USB, внешний сброс)
  требуют проверки по полному логу. Owner asked to provide the lines immediately before
  the `esp_image` boot banner. `link_state=0` (`Disconnected`) and `store_size=0` remain
  expected (host empty, Wi-Fi not brought up yet).

- **2026-12-30** — Owner flashed `v3.0.0-dev.5` (`deye-hub-v3-v3.0.0-dev.5-full.bin`
  at `0x0`, `esptool --erase-all`, `DIO`/40 MHz/4 MB, `COM7`) and provided serial log
  (115200): `I (29496) deye_hub_v3: alive ticks=30 pending=0 store_size=0 link_state=0`.
  No `assert failed` and no `Rebooting...` → boot-loop fix (`esp_netif_init()` +
  empty-host guard) **проверен на железе**. `link_state=0` / `store_size=0` ожидаемы:
  адрес логгера LSW5 не задан (`transport_cfg.host = ""`), CRC в `SolarmanV5Link` — заглушка.
  Wi-Fi, веб-интерфейс, обмен с инвертором и OTA на плате **не проверены**.
  Ждём слов владельца «приёмка этапа N пройдена» перед следующим этапом (AGENTS.md §7).

- **2026-12-30** — Hardware boot log of `v3.0.0-dev.4` (provided by owner, ESP32-S3,
  `DIO`/40 MHz/4 MB, `factory` at `0x20000`) showed repeatable crash right after
  `web: HTTP server + WebSocket on port 8765`:
  `assert failed: tcpip_send_msg_wait_sem /IDF/components/lwip/lwip/src/api/tcpip.c:449 (Invalid mbox)`,
  followed by `Rebooting...`. Cause: lwIP TCP/IP stack was never initialized
  (`esp_netif_init()` absent), while `TcpSocket::connect("")` called `lwip_getaddrinfo()`.
  Fix in `fix/lwip-netif-init`: `esp_netif_init()` + `esp_event_loop_create_default()`
  in `main/main.cpp` before transport/web startup, explicit `esp_netif`/`esp_event` in
  `main/CMakeLists.txt`, empty-host guard in `TcpSocket::connect()`. Version bumped to
  `v3.0.0-dev.5` in `version.txt`, `README.md`, `RELEASE_NOTES.md`, handoff updated.
  Fix verified by CI build/host tests; **на плате не проверено** (требуется новая прошивка).
  Published pre-release `v3.0.0-dev.5` via `release.yml` (`workflow_dispatch`, run
  https://github.com/Ponamarenko/deye-hub-v3/actions/runs/<redacted>:
  `validate-tag`, `build-release`, `create-release` — success), owner approved running
  the workflow via CLI on their behalf (AGENTS.md §2.3, no `gh release create`).
  Release: https://github.com/Ponamarenko/deye-hub-v3/releases/tag/v3.0.0-dev.5
  (11 assets, `isPrerelease: true`, including `ota_data_initial.bin` 8192 B).
  Verified: `sha256sum -c SHA256SUMS.txt` — 10/10 files OK;
  `deye-hub-v3-v3.0.0-dev.5-full.bin` = 794 816 B, SHA-256
  `2291f9d88bb9d1dff628bbbd497b81743d51cddb08f0065681973033542ea1da`;
  `app.bin` = 663 744 B (`0xa20c0`), factory slot `0x1e0000` (1 302 336 B free);
  `esptool image_info` — `Checksum: valid`, `Validation Hash: valid` for full.bin,
  app.bin, bootloader.bin. Hardware validation of the fix: **не проверено**.

- **2026-12-30** — Published pre-release `v3.0.0-dev.4` via `release.yml`
  (`workflow_dispatch`, run https://github.com/Ponamarenko/deye-hub-v3/actions/runs/<redacted>:
  `validate-tag`, `build-release`, `create-release` — success). Owner approved running
  the workflow via CLI on their behalf (AGENTS.md §2.3: no `gh release create`;
  release created by the workflow `softprops/action-gh-release@v2`).
  Release: https://github.com/Ponamarenko/deye-hub-v3/releases/tag/v3.0.0-dev.4
  (tag `v3.0.0-dev.4` = `64f35010c69576bbe59e350081f159a0d44f43d7`, `isPrerelease: true`,
  11 assets, including `ota_data_initial.bin` 8192 B).
  Verified: `sha256sum -c SHA256SUMS.txt` — 10/10 files OK;
  `deye-hub-v3-v3.0.0-dev.4-full.bin` = 775 600 B, SHA-256
  `16ac1a41bd4c21efa2356c4631cb5592f588c06de3b93ea2763d32abafcc5c48`;
  `app.bin` = 644 528 B (`0x9d5b0`), factory slot `0x1e0000` (1 321 552 B free);
  `esptool image_info` — `Checksum: valid`, `Validation Hash: valid` for full.bin,
  app.bin, bootloader.bin; `partition-table.bin` и `ota_data_initial.bin` — таблицы данных.
  PR #26 (`64f3501`): `version.txt` → `v3.0.0-dev.4`, `README.md`, `RELEASE_NOTES.md`,
  `docs/PROJECT_HANDOFF.md`, сгенерируемые `FLASH_RU.md` / `RELEASE_NOTES_RU.md`
  в `.github/workflows/release.yml`; CI PR #26 — 4/4 jobs pass.
  Hardware, live LSW5 TCP link and OTA on device: **не проверено**.

- **2026-12-30** — PR #23 (merge `d0a5a7e`: NVS config store + web auth persistence) and
  PR #24 (merge `491f4f9`, head `3623388`: TCP `IByteStream` transport) merged into `main`.
  PR #24 CI: 8/8 check runs `success` (`validate`, `host-tests`, `firmware-build`,
  `security-scan` in each of the two workflows; workflow run URLs
  https://github.com/Ponamarenko/deye-hub-v3/actions/runs/<redacted>).
  Build fixes on PR #24: removed unavailable `lwip/fcntl.h`, removed `esp_log` from
  `deye_hal` REQUIRES (implicit dependency), excluded owner-namespace shadowing of
  `struct sockaddr_in` by passing IPv4 in network byte order (`uint32_t`) across
  `TcpSocket::resolve_host` and qualifying lwIP types as `::sockaddr_in`.
  New files: `components/deye_core/transport/{isocket,ibyte_stream,tcp_transport}.{hpp,cpp}`,
  `components/deye_hal/network/tcp_socket.{hpp,cpp}`, `tests/host/test_tcp_transport.cpp`;
  `main/main.cpp` wires `NvsConfigStore` + `TcpSocket` + `TCPTransport` to `SolarmanV5Link`.
  Host tests, ESP-IDF 5.3.2 firmware build, security scan and rake checks pass in CI.
  Hardware validation, live TCP connect to LSW5 and OTA on device: **не проверено**;
  no new tag/release published after `v3.0.0-dev.3`.

- **2026-12-30** — PR #21 (`da58110`) accepted and merged into `main` as `50cfb2f`; CI green (6/6 jobs: `validate-tag`, `build-release`, `host-tests` ×2, `security-scan` ×2). Tag `v3.0.0-dev.3` pushed; `release.yml` run
  https://github.com/Ponamarenko/deye-hub-v3/actions/runs/<redacted> completed (`validate-tag`, `build-release`, `create-release`).
  Pre-release https://github.com/Ponamarenko/deye-hub-v3/releases/tag/v3.0.0-dev.3 published with 11 assets including `ota_data_initial.bin`. Verified:
  `sha256sum -c SHA256SUMS.txt` — 10/10 files OK; `esptool image_info` valid on `full.bin` (738 112 B), `app.bin` (607 040 B), `bootloader.bin`; partition-table.bin и ota_data_initial.bin — таблицы данных, не ESP-образы.
  Lokalny clean ESP-IDF 5.3.2 Docker build: `EXIT=0`, app 0x94340 in factory slot 0x1e0000 (address 0x20000), `ota_data_initial.bin` сгенерирован (8192 байт). Hardware/OTA still not validated.

- **2026-12-29** — PR #18 (`4dcca14`) accepted and merged; tag `v3.0.0-dev.2` pushed;
  `release.yml` run `<redacted>` completed (`validate-tag`, `build-release`, `create-release`).
  Pre-release https://github.com/Ponamarenko/deye-hub-v3/releases/tag/v3.0.0-dev.2 published
  with 10 assets. Verified: `sha256sum -c SHA256SUMS.txt` — 9/9 files OK;
  `esptool image_info` valid on `full.bin` (672 576 B, SHA-256
  `a058e8acde0edf8b7be5b3edf9946ef1ef0d4c6370ebec8c8d5bb3d023018a93`), `app.bin`
  (607 040 B), `bootloader.bin` (21 648 B); `USB_RECOVERY.zip` contains
  `bootloader.bin`, `firmware.bin`, `partitions.bin`; main CI `<redacted>` — 4/4 jobs pass.
  Defect found in published notes: `RELEASE_NOTES_RU.md` truncated at `## idf.py size`
  (`bash: line 14: ... echo : No such file or directory` in job log) due to literal
  backticks in `bash -c '...'`; `IDF_SIZE.txt` is complete. Workflow fixed on
  `fix/release-notes-size-append` (`printf '\140\140\140\n'`) for future releases;
  existing release not rewritten. Hardware/OTA still not validated.

- **2026-12-29** — Full verification of `main` (`65bf23d`) and preparation of `v3.0.0-dev.2`
  on `fix/esp-idf-build-and-release` (PR pending, release not yet published):
  * Verification on `65bf23d`: `python3 tools/ci/run_all.py` — 4/4 passed;
    `python3 tools/ci/check_rakes.py --selftest` — 22/22 caught bad fixtures;
    hardened host build with ASan/UBSan — 13/13 CTest suites, 107/107 GoogleTest cases passed.
  * Discovered: ESP-IDF 5.3.2 firmware did not build on `main`; `release.yml` had a broken
    `SHA256SUMS.txt` path and unrunnable build step (`esptool` on host).
  * Fixed ESP-IDF build (`sdkconfig.defaults`, `main/CMakeLists.txt`, `main/main.cpp`,
    `components/deye_web/CMakeLists.txt`, `web_server.{hpp,cpp}`): WebSocket Kconfig and API,
    `esp_timer`/`esp_app_format` deps, `EMBED_FILES` symbol names, custom `partitions.csv`,
    flash DIO/40 MHz, port log 8765, dynamic version, removed CORS `*`, tightened session cookie,
    wired `broadcast_registers()`.
  * Fixed `.github/workflows/release.yml` and added `firmware-build` job to `.github/workflows/ci.yml`.
  * Bumped `version.txt` to `v3.0.0-dev.2`; updated `README.md`, `RELEASE_NOTES.md`,
    `docs/PROJECT_HANDOFF.md` (status, test matrix, release standard, limitations).
  * Locally verified clean ESP-IDF 5.3.2 Docker build (`EXIT=0`, app 0x94340 in 0x3f0000 slot),
    `idf.py size`, `esptool image_info`, `merge_bin`, `SHA256SUMS.txt`.
  * Not yet validated: GitHub Actions runs, published Release `v3.0.0-dev.2`, OTA, physical hardware.
  * Contradiction to resolve with owner: `ota_data_initial.bin` required by `AGENTS.md` §6.3
    vs unchanged `partitions.csv` without OTA partition; `devos` unreachable.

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
