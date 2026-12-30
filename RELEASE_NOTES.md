# Release Notes — Deye Hub v3

## Версия
`v3.0.0-dev.4` (единственный источник версии — `version.txt`, тег должен совпадать с ним)

## Что изменено относительно `v3.0.0-dev.3`
- **Конфигурация и авторизация (PR #23, merge `d0a5a7e`):**
  - `components/deye_hal/nvs_config_store.{hpp,cpp}`: `NvsConfigStore` — реализация
    `deye_config::IConfigStore` поверх ESP-IDF NVS (пространство `deye_config`),
    без паролей по умолчанию и без данных владельца в коде.
  - `components/deye_web/web_server.{hpp,cpp}`: авторизация и сохранение настроек
    через NVS; заглушка проверки пароля убрана.
  - `main/main.cpp`: инициализация `NvsConfigStore` при старте; передача хранилища
    в `WebServer::start()`.
  - `tests/host/test_config.cpp`: добавлены хост-тесты конфигурации.
- **TCP-транспорт (PR #24, merge `491f4f9`):**
  - `components/deye_core/transport/isocket.hpp`, `ibyte_stream.hpp`: интерфейсы
    `ISocket` и `IByteStream`, устраняющие циклическую зависимость `deye_core` ↔ `deye_hal`.
  - `components/deye_core/transport/tcp_transport.{hpp,cpp}`: `TCPTransport` —
    реализация `Transport` и `IByteStream` в чистом C++17; подключается к
    `SolarmanV5Link::set_stream()` для записи кадров.
  - `components/deye_hal/network/tcp_socket.{hpp,cpp}`: `TcpSocket` — реализация
    `ISocket` поверх lwIP (`lwip/sockets.h`, `lwip/netdb.h`, `lwip/inet.h`):
    разрешение IPv4 (`ip4addr_aton` / `lwip_getaddrinfo`), non-blocking connect
    с таймаутом через `select`, `SO_RCVTIMEO`, `lwip_send` / `lwip_recv`.
  - `main/main.cpp`: создаются `NvsConfigStore`, `TcpSocket` и `TCPTransport`;
    при успешном `connect()` transport передаётся в `link.set_stream()`.
    Адрес логгера по умолчанию пустой (`transport_cfg.host = ""`, порт `8899`,
    таймаут `5000` мс) — соединение с инвертором без настройки адреса не инициируется.
  - `tests/host/test_tcp_transport.cpp`: добавлены хост-тесты TCP-транспорта.
- **Исправления сборки ESP-IDF 5.3.2 в PR #24:** удалён недоступный
  `lwip/fcntl.h`, убрана явная зависимость `esp_log` из `deye_hal` REQUIRES,
  устранено затенение `::sockaddr_in` объявлением внутри `namespace deye_hal`
  (IPv4 передаётся как `uint32_t` в network byte order, типы lwIP квалифицированы `::`).
- **Документация (PR #25, merge `717cfa3`):** `docs/PROJECT_HANDOFF.md` приведён
  к статусу `main`; `README.md` и `RELEASE_NOTES.md` обновлены для `v3.0.0-dev.4`;
  сгенерируемые workflow `FLASH_RU.md` и `RELEASE_NOTES_RU.md` приведены к NVS-авторизации.

## Матрица проверено / не проверено

| Проверка | Статус | Вывод команды |
|----------|--------|---------------|
| Хост-тесты (15/15 наборов, 124/124 cases, ASan/UBSan) | проверено | `ctest --test-dir build/host --output-on-failure` в `ci.yml` / `release.yml` |
| CI проверки (`run_all.py`) | проверено | `python3 tools/ci/run_all.py` — 4/4 passed |
| Rakes selftest | проверено | `python3 tools/ci/check_rakes.py --selftest` — 22/22 caught bad fixtures |
| Сборка ESP-IDF 5.3.2 (ci.yml) | проверено | `firmware-build` — success на коммите `717cfa3` |
| `esptool image_info` (bootloader, app, full.bin) | проверено | `Checksum: valid`, `Validation Hash: valid` для всех трёх образов в workflow `release.yml` |
| `ota_data_initial.bin` | проверено | сгенерирован ESP-IDF из `partitions.csv`, 8192 байт |
| Публикация релиза `v3.0.0-dev.4` | проверено | https://github.com/Ponamarenko/deye-hub-v3/releases/tag/v3.0.0-dev.4 (pre-release, 11 ассетов); `sha256sum -c SHA256SUMS.txt` — 10/10 files OK |
| Физическое железо (Deye SUN-12K-SG02LP1-EU-AM3) | **не проверено** | владелец прошивает через Flash Download Tool |
| Реальное TCP-соединение с LSW5 и обмен Solarman V5 | **не проверено** | адрес логгера не задан, нет доступа к плате |
| OTA на устройстве | **не проверено** | нет доступа к плате |

## Контрольная сумма основного образа
`deye-hub-v3-v3.0.0-dev.4-full.bin` (775 600 байт):
SHA-256 `16ac1a41bd4c21efa2356c4631cb5592f588c06de3b93ea2763d32abafcc5c48`.

## Что должен проверить владелец
1. Скачать `deye-hub-v3-v3.0.0-dev.4-full.bin` и сверить SHA-256 по `SHA256SUMS.txt`.
2. Прошить плату ESP32-S3 по инструкции `FLASH_RU.md` через Flash Download Tool по USB.
3. Открыть веб-интерфейс на порту 8765, задать пароль при первом входе;
   убедиться, что после перезагрузки пароль сохраняется в NVS.
4. Указать IP-адрес логгера LSW5 в настройках и проверить чтение регистров.
5. Зафиксировать приёмку на железе.

## Известные ограничения
- Физическое железо, реальное соединение с LSW5 и OTA на устройстве не проверяются
  без доступа к плате.
- Запись в инвертор, MQTT, Home Assistant, BLE, RS485 и история на плате не реализованы.
- `TransportFactory` остаётся заглушкой; `RegisterScanner` пока не подключён
  к ручной команде в `deye_web`.
- CRC в structural-кодеке `SolarmanV5Link` — заглушка; код не готов к обмену
  с живым инвертором без проверки на железе.
