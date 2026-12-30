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
| `esptool image_info` (bootloader, app, full.bin) | проверено | `Checksum: valid`, `Validation Hash: valid` для всех трёх образов в workflow `release.yml` |
| `ota_data_initial.bin` | проверено | сгенерирован ESP-IDF из `partitions.csv`, 8192 байт |
| Публикация релиза `v3.0.0-dev.5` | проверено | https://github.com/Ponamarenko/deye-hub-v3/releases/tag/v3.0.0-dev.5 (pre-release, 11 ассетов); `sha256sum -c SHA256SUMS.txt` — 10/10 files OK |
| Устранение аварии `Invalid mbox` на железе | проверено | владелец прошил `v3.0.0-dev.5`, лог: `I (29496) deye_hub_v3: alive ticks=30 pending=0 store_size=0 link_state=0`, без `assert failed` |
| Повторный перезапуск после ~240 с на железе | **не диагностирован** | в расширенном логе `alive ticks=240` (239497 ms) → новая загрузка `esp_image` (278 ms); причина по фрагменту не видна, запрошен полный лог с `rst:0x...` |
| Физическое железо (Deye SUN-12K-SG02LP1-EU-AM3): Wi-Fi, веб, обмен с инвертором, OTA | **не проверено** | проверен только запуск и цикл `alive`; адрес логгера не задан, Wi-Fi не включён |
| Реальное TCP-соединение с LSW5 и обмен Solarman V5 | **не проверено** | адрес логгера не задан, CRC в кодеке — заглушка |
| OTA на устройстве | **не проверено** | нет доступа к плате |

## Контрольная сумма основного образа
`deye-hub-v3-v3.0.0-dev.5-full.bin` (794 816 байт):
SHA-256 `2291f9d88bb9d1dff628bbbd497b81743d51cddb08f0065681973033542ea1da`.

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
