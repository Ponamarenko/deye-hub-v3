# Release Notes — Deye Hub v3

## Версия
`v3.0.0-dev.5` (единственный источник версии — `version.txt`, тег должен совпадать с ним)

## Что изменено относительно `v3.0.0-dev.4`
- **Исправление аварийного перезапуска на железе (PR fix/lwip-netif-init):**
  - `main/main.cpp`: добавлен вызов `esp_netif_init()` (инициализация TCP/IP-стека lwIP)
    и `esp_event_loop_create_default()` до создания `TcpSocket` / `TCPTransport` и
    запуска HTTP-сервера. Причина падения в `v3.0.0-dev.4`:
    `assert failed: tcpip_send_msg_wait_sem .../lwip/src/api/tcpip.c:449 (Invalid mbox)` —
    `lwip_getaddrinfo()` обращался к неинициализированному mbox стека lwIP.
  - `main/CMakeLists.txt`: добавлены явные зависимости `esp_netif` и `esp_event`.
  - `components/deye_hal/network/tcp_socket.cpp`: `TcpSocket::connect()` отклоняет
    пустой хост до вызова `resolve_host()` / DNS.

## Матрица проверено / не проверено

| Проверка | Статус | Вывод команды |
|----------|--------|---------------|
| Хост-тесты (15/15 наборов, 124/124 cases, ASan/UBSan) | проверено | `ctest --test-dir build/host --output-on-failure` в `ci.yml` / `release.yml` |
| CI проверки (`run_all.py`) | проверено | `python3 tools/ci/run_all.py` — 4/4 passed |
| Rakes selftest | проверено | `python3 tools/ci/check_rakes.py --selftest` — 22/22 caught bad fixtures |
| Сборка ESP-IDF 5.3.2 (ci.yml) | проверено | `firmware-build` — success |
| `esptool image_info` (bootloader, app, full.bin) | в workflow `release.yml` | выполняется при сборке релиза |
| `ota_data_initial.bin` | в workflow `release.yml` | генерируется ESP-IDF из `partitions.csv` |
| Устранение перезапуска на железе | **требует проверки владельцем** | лог `v3.0.0-dev.4` содержал `Invalid mbox`; исправление проверено сборкой, не на плате |
| Физическое железо (Deye SUN-12K-SG02LP1-EU-AM3) | **не проверено** | владелец прошивает через Flash Download Tool / esptool |
| Реальное TCP-соединение с LSW5 и обмен Solarman V5 | **не проверено** | адрес логгера не задан, CRC в кодеке — заглушка |
| OTA на устройстве | **не проверено** | нет доступа к плате |

## Контрольная сумма основного образа
Будет заполнена после публикации релиза через `release.yml`.

## Что должен проверить владелец
1. Скачать `deye-hub-v3-v3.0.0-dev.5-full.bin` и сверить SHA-256 по `SHA256SUMS.txt`.
2. Прошить плату ESP32-S3 по инструкции `FLASH_RU.md` через Flash Download Tool или `esptool`.
3. Убедиться, что в логах порта (115200) нет `assert failed` и повторных перезапусков;
   должны появляться строки `alive ticks=...`.
4. Дальнейшая доработка (Wi-Fi, подключение адреса логгера, веб-интерфейс) — следующий этап.

## Известные ограничения
- Физическое железо и OTA на устройстве не проверяются без доступа к плате.
- Запись в инвертор, MQTT, Home Assistant, BLE, RS485 и история на плате не реализованы.
- `TransportFactory` остаётся заглушкой; `RegisterScanner` пока не подключён
  к ручной команде в `deye_web`; Wi-Fi в прошивке не включается.
- CRC в structural-кодеке `SolarmanV5Link` — заглушка.
