# Release Notes — Deye Hub v3

## Версия
`v3.0.0-dev.1` (тег совпадает с `version.txt`)

## Что изменено
- **R1–R22: реестр граблей** — `tools/ci/check_rakes.py` реализует все 22 правила из AGENTS.md §5. Каждое правило имеет плохую фикстуру в `tools/ci/fixtures/bad/`, `--selftest` подтверждает, что все 22 правила ловят свои плохие фикстуры (22/22).
- **Релизный образ** — `.github/workflows/release.yml`: `esptool merge_bin` по адресу `0x0`, `esptool image_info` на всех артефактах (bootloader, app, full.bin), проверка размера приложения против лимита слота (0x3f0000).
- **Карта регистров** — `registers/registers.csv`: `0x0140` помечен как `unknown` (масштаб не подтверждён), без эвристического масштаба.
- **Хост-тесты** — `tests/host/CMakeLists.txt` и `test_register_map.cpp`: путь к `registers.csv` через `DEYE_REPO_ROOT`.
- **CI** — `run_all.py`: Structure, Secrets, Version, Rakes — все проверки зелёные.

## Матрица проверено / не проверено

| Проверка | Статус | Вывод команды |
|----------|--------|---------------|
| Сборка host-тестов | проверено | `cmake --build build/host -j4` — Built target test_register_map, 13/13 passed |
| Host-тесты (ctest) | проверено | `ctest --test-dir build/host` — 13/13 tests passed, 0 failed |
| CI проверки (run_all.py) | проверено | `python3 tools/ci/run_all.py` — все 4 проверки passed |
| Rakes selftest | проверено | `python3 tools/ci/check_rakes.py --selftest` — 22/22 caught bad fixtures |
| Сборка ESP-IDF firmware | **не проверено** | нужен CI run из `release.yml` |
| Физическое железо (Deye SUN-12K-SG02LP1-EU-AM3) | **не проверено** | владелец прошивает через Flash Download Tool, не запускает сборку |

## Что должен проверить владелец
1. Проверить сборку прошивки на ESP-IDF (workflow `release.yml` или локальный сервер сборки devos).
2. Прошить `deye-hub-v3-v3.0.0-dev.1-full.bin` на плату ESP32-S3 через Flash Download Tool.
3. Убедиться, что HTTP API и WebSocket работают в локальной сети.
4. Подтвердить соответствие версии тега и `version.txt`.

## Известные ограничения
- Физическое железо не проверялось.
- Запись в инвертор, MQTT, Home Assistant, BLE, RS485 не реализованы (по AGENTS.md §2).
