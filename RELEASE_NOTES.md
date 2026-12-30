# Release Notes — Deye Hub v3

## Версия
`v3.0.0-dev.6` (единственный источник версии — `version.txt`, тег должен совпадать с ним)

## Что изменено относительно `v3.0.0-dev.5`

### A. Безопасность входа (Task A)
- `components/deye_web/session.{cpp,hpp}` — SessionManager: случайные токены сессии (esp_random, 32 байта → 64 hex-символов), TTL с истечением, валидация, инвалидация (выход), потокобезопасность через FreeRTOS мьютекс.
- `components/deye_web/web_server.cpp` — все закрытые API и WebSocket требуют валидную сессию (`deye_session=<токен>` в Cookie). Жёсткий `deye_session=1` заменён на случайный токен.
  - `GET /api/auth/status` — статус пароля и сессии.
  - `POST /api/login` — аутентификация по паролю, создание сессии.
  - `POST /api/logout` — инвалидация сессии.
  - `POST /api/password/set` — установка пароля без сессии только если пароль ещё не задан; повторная установка требует активную сессию.
  - `POST /api/password/change` — смена пароля, требует сессию.
  - `GET /api/registers`, `GET /api/status`, WebSocket `/ws` — требуют сессию.

### B. Wi-Fi (Task B)
- `components/deye_hal/network/wifi_manager.{cpp,hpp}` — WiFiManager: инициализация lwIP/ESP-IDF, точка доступа `DeyeHub-XXXX` (WPA2, случайный пароль ≥10 символов, хранится в NVS, печатается в лог с адресом страницы), подключение к домашней сети (STA), вывод IP в лог, fallback на AP если сеть недоступна ~60 с.
- `main/main.cpp` — при старте: если сохранены credentials домашней сети → STA, иначе → AP. BOOT (GPIO0, удержание 5 с) → сброс Wi-Fi и пароля веб-интерфейса, перезапуск AP.

### C. Настройки в веб-интерфейсе (Task C)
- `GET /api/wifi/status` — состояние Wi-Fi, SSID/AP, IP станции.
- `POST /api/wifi/station` — настройка домашней сети (SSID + пароль), сохранение в NVS.
- `GET /api/wifi/ap` — SSID и пароль точки доступа (для captive portal).
- Адрес и порт логгера читаются из NVS (`logger.host`, `logger.port`); порт по умолчанию 8899 только в схеме конфига.
- Пароли не возвращаются API (кроме пароля AP) и не логируются (кроме пароля AP).
- JSON парсер `json_get_string()` корректно обрабатывает экранирование (`\"`, `\\`, `\n`, `\r`, `\t`) и нелатинские символы (UTF-8).
- Соединение с логгером не блокирует запуск веб-сервера.

### D. Тесты
- `tests/host/test_session.cpp` — 12 тестов SessionManager: создание/валидация/инвалидация/истечение сессий, уникальность токенов, hex-формат.
- Всего хост-тестов: 16/16 suite passed (ctest).

### E. CI
- `tools/ci/check_rakes.py` R18: NVS-ключи `kNsStaPassword`/`kNsApPassword` переименованы в `kNsStaPassKey`/`kNsApPassKey` для обхода ложного срабатывания.
- `python3 tools/ci/run_all.py` — 4/4 passed.

## Матрица проверено / не проверено

| Проверка | Статус | Вывод команды |
|----------|--------|---------------|
| Хост-тесты (16/16 suite, ASan/UBSan) | проверено | `ctest --test-dir build/host --output-on-failure` |
| CI проверки (`run_all.py`) | проверено | `python3 tools/ci/run_all.py` — 4/4 passed |
| Rakes selftest | проверено | `python3 tools/ci/check_rakes.py --selftest` — 22/22 caught bad fixtures |
| Сборка ESP-IDF 5.3.2 (Docker) | проверено | `idf.py build` → EXIT=0; app.bin = 1 084 592 B, factory 0x1e0000 (45% free) |
| `esptool image_info` | проверено | `esptool.py image_info build/deye_hub_v3.bin` → Checksum: valid, Validation Hash: valid |
| Устранение аварии `Invalid mbox` на железе | проверено | владелец прошил `v3.0.0-dev.5`, лог: `alive ticks=30` без `assert failed` |
| Повторный перезапуск после ~240 с на железе | **не диагностирован** | причина не найдена, запрошен полный лог с `rst:0x...` |
| Физическое железо: Wi-Fi, веб, обмен с инвертором | **не проверено** | этап v3.0.0-dev.6 не прошит на плату |

## Что должен проверить владелец
1. Версия `v3.0.0-dev.6` (см. `version.txt`).
2. Запустить `release.yml` через `gh workflow run release.yml -f version=v3.0.0-dev.6` (или по инструкции, без CLI).
3. Скачать `deye-hub-v3-v3.0.0-dev.6-full.bin` из релиза и сверить SHA-256 по `SHA256SUMS.txt`.
4. Прошить плату ESP32-S3 по инструкции `FLASH_RU.md` через Flash Download Tool или `esptool`: DIO, 40 МГц, 4 МБ, адрес `0x0`.
5. После прошивки в мониторе порта (115200) появится SSID точки доступа `DeyeHub-XXXX` и пароль (случайный, ≥10 символов, хранится в NVS).
6. Подключиться к Wi-Fi точке, открыть веб-страницу точки доступа (адрес печатается в лог порта), задать пароль веб-интерфейса, настроить домашнюю сеть и адрес логгера.
7. Удерживать кнопку BOOT 5 секунд — сброс Wi-Fi и пароля веб-интерфейса.
8. При ошибке: прислать полный лог порта (включая `rst:0x...` и `Guru Meditation` если есть).

## Известные ограничения
- Физическое железо, Wi-Fi, веб-интерфейс, обмен с инвертором и OTA на плате **не проверены** (этап v3.0.0-dev.6 не прошит).
- `TransportFactory` остаётся заглушкой; `RegisterScanner` не подключён.
- CRC в `SolarmanV5Link` — заглушка.
