# Deye Hub v3 — прошивка для ESP32-S3

## Описание проекта

Deye Hub v3 — прошивка для ESP32-S3 на ESP-IDF 5.x с ядром на чистом C++17.
Предназначена для чтения данных гибридного инвертора Deye SUN-12K-SG02LP1-EU-AM3
через Wi-Fi-логгер LSW5 (Solarman V5, TCP 8899) и отдачи данных через локальный
веб-интерфейс, HTTP API и WebSocket.

Текущая сборка содержит веб-интерфейс на украинском языке (порт **8765**),
ядро планировщика, Store, автомат связи, кодеки Modbus FC03 и Solarman V5,
сканер регистров по явной команде, NVS-хранилище конфигурации и авторизации,
TCP-транспорт поверх lwIP и хост-тесты. Опрос реального инвертора
и передача телеметрии в Store ещё не подключены: адрес логгера по умолчанию
пустой, `TransportFactory` — заглушка.

## Статус проекта

- **Версия:** `v3.0.0-dev.5` (единственный источник версии — `version.txt`, тег совпадает с ним)
- **Веха:** M0 — основание и ядро; предварительный выпуск (pre-release)
- **Сборка ESP32-S3 (ESP-IDF 5.3.2):** проверена в CI и в workflow релиза
- **Хост-тесты:** 13/13 наборов, ASan/UBSan
- **Приёмка на железе:** не выполнена

## Как скачать образ

Готовые образы публикуются в [GitHub Releases](https://github.com/Ponamarenko/deye-hub-v3/releases)
только workflow `release.yml` из тега `v3.*`. Все `dev`- и `rc`-выпуски — предварительные
(pre-release); «Latest» остаётся у стабильной ветки 1.7.x до приёмки 3.0.0 владельцем.

В каждом релизе:
- `deye-hub-v3-<версия>-full.bin` — полный образ для адреса `0x0`
- `bootloader.bin`, `partition-table.bin`, `app.bin` — отдельные образы
- `USB_RECOVERY.zip` — архив для Flash Download Tool
- `SHA256SUMS.txt` — контрольные суммы
- `FLASH_RU.md` — инструкция по прошивке по USB (без командной строки)
- `RELEASE_NOTES_RU.md`, `IDF_SIZE.txt` — примечания и вывод `idf.py size`
- `deye-hub-v3-<версия>-src.tar.gz` — архив исходного кода

Прошивку на плату выполняет владелец вручную по инструкции `FLASH_RU.md`.

## Структура проекта

```
deye-hub-v3/
├── README.md                 # Этот файл
├── LICENSE                   # MIT License
├── AGENTS.md                 # Правила работы агентов
├── version.txt               # Единственный источник версии
├── CMakeLists.txt            # Конфигурация сборки ESP-IDF
├── sdkconfig.defaults        # Настройки по умолчанию ESP-IDF
├── partitions.csv            # Таблица разделов (factory, ota_1, data/ota)
├── main/                     # Точка входа приложения
├── components/
│   ├── deye_core/            # Чистый C++17: scheduler, store, link, modbus, protocol
│   ├── deye_config/          # IConfigStore + InMemoryConfigStore
│   ├── deye_hal/             # Аппаратный абстрактный слой
│   ├── deye_services/        # Сервисы: survey
│   └── deye_web/             # Веб-интерфейс, HTTP API, WebSocket (порт 8765)
├── registers/                # Карта регистров (registers.csv)
├── sim/                      # Симулятор LSW5
├── tests/host/               # Хост-тесты (GoogleTest, ASan/UBSan)
├── tools/ci/                 # Проверки структуры, секретов, версии, R1–R22
├── docs/                     # PROJECT_HANDOFF.md, rakes.md, decisions.md
├── RELEASE_NOTES.md          # Примечания к текущей версии
└── .github/workflows/        # ci.yml, release.yml
```

## Ограничения

1. **Нет записи в инвертор** — только чтение (AGENTS.md §2.6, R22).
2. **Нет MQTT, Home Assistant, BLE, RS485 и истории на плате** — на текущей плате
   в веб-интерфейсе присутствуют только пустые страницы-заглушки.
3. **Нет проверенного соединения с LSW5** — `TCPTransport` / `TcpSocket` подключены
   к `SolarmanV5Link`, но адрес логгера по умолчанию пустой, `TransportFactory`
   возвращает `nullptr`, а CRC в кодеке `SolarmanV5Link` — заглушка.
4. **Авторизация через NVS** (`NvsConfigStore`) реализована, но не проверена на железе;
   не использовать устройство в сети до приёмки.
5. **Нет проверки на физическом железе, реальном соединении с LSW5 и OTA.**

Подробный статус, результаты проверок и план работ — `docs/PROJECT_HANDOFF.md`.

## Лицензия

MIT License — см. файл `LICENSE`.
