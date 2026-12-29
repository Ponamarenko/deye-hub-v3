# Release Notes — Deye Hub v3

## Версия
`v3.0.0-dev.2` (единственный источник версии — `version.txt`, тег должен совпадать с ним)

## Что изменено
- **Исправление сборки ESP32-S3 (ESP-IDF 5.3.2):**
  - `sdkconfig.defaults`: включён `CONFIG_HTTPD_WS_SUPPORT=y`, заданы `CONFIG_PARTITION_TABLE_CUSTOM=y` с `partitions.csv`, `CONFIG_ESPTOOLPY_FLASHMODE_DIO=y`, `CONFIG_ESPTOOLPY_FLASHFREQ_40M=y`; удалён неизвестный символ `CONFIG_DEYE_HUB_VERSION_FILE`.
  - `main/main.cpp`: исправлен путь включения `web_server.hpp`, версия берётся из `esp_app_get_description()` (из `version.txt`), лог порта исправлен на 8765, добавлен вызов `broadcast_registers()`.
  - `components/deye_web/CMakeLists.txt`: добавлены зависимости `esp_timer`, `esp_app_format`.
  - `components/deye_web/web_server.cpp`: включён `esp_timer.h`, API WebSocket приведено к ESP-IDF 5.3.2 (`httpd_uri_t.is_websocket`, `httpd_ws_recv_frame`/`httpd_ws_send_frame`), исправлены символы `EMBED_FILES`, удалён CORS `*`, проверка сессии усилена до `deye_session=1`, неиспользуемый `g_session_valid` удалён, версия в `/api/status` берётся из образа.
  - `main/CMakeLists.txt`: добавлена зависимость `esp_app_format`.
- **Релизный конвейер (`.github/workflows/release.yml`):**
  - исправлено создание `SHA256SUMS.txt` (ранее `cd release && sha256sum * > SHA256SUMS.txt` создавал файл внутри `release/release`);
  - сборка, `idf.py size`, `esptool merge_bin`, `esptool image_info`, проверка размера приложения против слота `0x3f0000`, формирование `USB_RECOVERY.zip`, `FLASH_RU.md`, `RELEASE_NOTES_RU.md`, `IDF_SIZE.txt` и архива исходников выполняются в одном шаге внутри `espressif/idf:v5.3.2`;
  - `esptool image_info` вызывается только для загрузочных образов (`full.bin`, `app.bin`, `bootloader.bin`); `partition-table.bin` — таблица разделов, не ESP-образ;
  - `ota_data_initial.bin` не создаётся, потому что текущая `partitions.csv` содержит единственную фабричную область `factory` без OTA-разделов (см. противоречие ниже).
- **CI (`.github/workflows/ci.yml`):** добавлена задача `firmware-build` (сборка ESP32-S3, `idf.py size`, `esptool image_info`).
- **Документация:** `README.md`, `RELEASE_NOTES.md`, `docs/PROJECT_HANDOFF.md` приведены к версии `v3.0.0-dev.2` и фактическому статусу.

## Матрица проверено / не проверено

| Проверка | Статус | Вывод команды |
|----------|--------|---------------|
| Сборка host-тестов | проверено | `cmake --build build/host -j4` — 13/13 passed, 0 failed |
| Host-тесты (ctest, ASan/UBSan) | проверено | `ctest --test-dir build/host --output-on-failure` — 13/13 tests passed, 107/107 GTest cases passed |
| CI проверки (`run_all.py`) | проверено | `python3 tools/ci/run_all.py` — все 4 проверки passed |
| Rakes selftest | проверено | `python3 tools/ci/check_rakes.py --selftest` — 22/22 caught bad fixtures |
| Сборка ESP-IDF 5.3.2 (чистый каталог, Docker) | проверено локально | `idf.py build` + `idf.py size` — `EXIT=0`, `deye_hub_v3.bin` 0x94340 (606 928 байт), слот 0x3f0000, 85% free |
| `esptool image_info` (bootloader, app, full.bin) | проверено локально | `Checksum: valid`, `Validation Hash: valid` для загрузочных образов |
| `emit` ассетов релиза (`merge_bin`, `SHA256SUMS.txt`) | проверено локально (симуляция шагов workflow) | `Wrote 0xa4340 bytes ... ready to flash to offset 0x0`, `SHA256SUMS.txt` создан |
| GitHub Actions `ci.yml` / `release.yml` | **не проверено** | запустится после push ветки/тега в GitHub |
| Публикация релиза `v3.0.0-dev.2` | **не выполнена** | ожидает приёмки PR владельцем и пуша тега |
| Физическое железо (Deye SUN-12K-SG02LP1-EU-AM3) | **не проверено** | владелец прошивает через Flash Download Tool |
| OTA на устройстве | **не проверено** | нет OTA-разделов в `partitions.csv` и нет доступа к плате |

## Противоречие требований (требуется решение владельца)

Требование `AGENTS.md` §6.3 включает `ota_data_initial.bin` в каждый релиз, но правила безопасности запрещают менять `partitions.csv`, а текущая таблица содержит только `factory` без OTA-разделов. ESP-IDF не генерирует `ota_data_initial.bin` для такой таблицы, а создание файла вручную запрещено §2.1. Предложение: на `v3.0.0-dev.2` публиковать релиз без `ota_data_initial.bin` с явной пометкой «OTA не поддерживается текущей таблицей разделов»; если нужен OTA — отдельное разрешение владельца на изменение `partitions.csv` и повторную проверку сборки.

## Что должен проверить владелец
1. Принять PR с зелёным CI.
2. После публикации релиза `v3.0.0-dev.2` скачать `deye-hub-v3-v3.0.0-dev.2-full.bin` и сверить SHA-256 по `SHA256SUMS.txt`.
3. Прошить плату ESP32-S3 по инструкции `FLASH_RU.md` через Flash Download Tool по USB.
4. Открыть веб-интерфейс на порту 8765, задать пароль при первом входе.
5. Зафиксировать приёмку на железе.

## Известные ограничения
- Физическое железо и OTA не проверялись; OTA не поддерживается текущей таблицей разделов.
- Запись в инвертор, MQTT, Home Assistant, BLE, RS485 и история на плате не реализованы.
- Авторизация — заглушка: пароль не проверяется и хранится только в оперативной памяти; подключение NVS ещё не выполнено.
- `TransportFactory` возвращает `nullptr`; опрос реального инвертора и наполнение `Store` не подключены.
