# Портал 1.7.5 в v3 — карта API

Источник: `Ponamarenko/deye-hub`, тег `v1.7.5-firmware` (только чтение):
`firmware/data/web/index.html`, `firmware/src/web/WebServer.cpp`, `firmware/src/web/LiveFields.cpp`.

Портал переносится как есть: тот же вид, меню, русские тексты, телефонная версия.
Серверная часть пишется на ESP-IDF под адреса и поля, которые читает портал.

## Таблица адресов, которые вызывает портал

| Адрес | Метод | Поля ответа, которые читает портал | Этап |
|---|---|---|---|
| `/` | GET | HTML портала (один самодостаточный файл) | A |
| `/status` | GET | `fw_version`, `ip`, `transport_connected`, `transport_name`, `transport_error`, `wifi_connected`, `rssi`, `uptime`, `partition`, `partition_name`, `device_id`, `hostname`, `read_only`, `local_lock`, `writes_enabled`, `heap`, `heap_psram`, `psram_found`, `reboot_reason`, `telemetry_available`, `telemetry_age_sec`, `wifi_quality`, `wifi_reconnects`, `wifi_last_disconnect_reason`, `poll_interval_sec`, `transport_timeout_ms`, `logger_sn`, `inverter_sn`, `inverter_serial`, `configured_logger_sn`, `autoconfig` | A (шапка и состояние платы); поля телеметрии — B |
| `/api/config` | GET | `wifi_ssid`, `wifi_password_set`, `hostname`, `static_ip`, `gateway`, `subnet`, `dns1`, `transport_mode`, `inverter_model`, `inverter_profile`, `protocol_version`, `inverter_ip`, `inverter_auto`, `inverter_sn`, `logger_http_user`, `logger_http_pass_set`, `modbus_slave_id`, `rs485_baud`, `ble_enabled`, `ble_stack_active`, `ble_mac`, `ble_keep_connected`, `read_only`, `local_lock`, `poll_interval_sec`, `transport_timeout_ms`, `poll_cold_every`, `device_id`, `ota_manifest_url`, `ap_always_on`, `fallback_ap`, `power_scale` | A: `wifi_ssid`, `wifi_password_set`; B: `inverter_ip`, `inverter_sn`; позже: остальные |
| `/scan` | GET | массив `[{ssid, rssi, encryption}]` (портал берёт первые 20 с `ssid`) | A |
| `/save?format=json` | POST (form-urlencoded) | `{"ok":true,"restarting":true}`; при ошибке — HTTP 400 с текстом причины. Портал читает `ok`, `error` и текст ответа | A (Wi-Fi), B (IP/SN логгера) |
| `/api/ap` | GET | `active`, `ssid`, `ip`, `sta_connected`, `allowed`, `failures` | A (раздел «Аварийная точка»), остальные кнопки неактивны |
| `/api/ap/recover` | POST | `{"ok":true}` | позже |
| `/api/live` | GET | `fields`: `pv_power`, `pv1_power`, `pv2_power`, `pv3_power`, `pv4_power`, `pv1_voltage`, `pv2_voltage`, `pv3_voltage`, `pv1_current`, `pv2_current`, `pv3_current`, `battery_power`, `battery_soc`, `battery_voltage`, `battery_current`, `battery_temperature`, `battery_state`, `battery_status_raw`, `battery_charge_today`, `battery_discharge_today`, `battery_charge_total`, `battery_discharge_total`, `battery_cycles`, `battery_rated_capacity`, `battery_rated_voltage`, `battery_max_voltage`, `battery_min_voltage`, `battery_soh`, `grid_power`, `grid_voltage`, `grid_current`, `grid_frequency`, `grid_connected`, `grid_ct_power`, `grid_energy_today`, `grid_energy_export_today`, `grid_energy_import_total`, `grid_energy_export_total`, `load_power`, `load_voltage`, `load_current`, `load_energy_today`, `load_energy_total`, `inverter_status`, `device_state`, `alarm`, `fault`, `serial_number`, `dc_temperature`, `ac_temperature`, `temperature` | B |
| `/api/history?points=120` | GET | массив точек истории мощности (график «История мощности») | позже |
| `/api/log` | GET | `lines`: массив строк | позже |
| `/api/discover/all` | GET | `started_s_ago`, `total`, `scanned`, `result`, `state`, `candidates`, `last_error` | позже |
| `/api/discover` | GET | статус поиска логгера | позже |
| `/api/discover/cancel` | POST | отмена поиска | позже |
| `/api/diagnostic/scan` | GET | `total_registers`, `current_index`, `success_count`, `fail_count`, `verify_pass`, `stable_count`, `unstable_count`, `link_unhealthy`, `running`, `results`: `[{addr, addr_dec, name, category, value, calculated, ascii, success}]` | позже |
| `/api/diagnostic/scan/start?model=` | POST | запуск сканера | позже |
| `/api/diagnostic/scan/stop` | POST | остановка сканера | позже |
| `/api/diagnostic/scan/verify` | POST | повторная проверка | позже |
| `/api/diagnostic/scan/export?format=csv` | GET | экспорт CSV | позже |
| `/api/diagnostic/scan/export?format=json` | GET | экспорт JSON | позже |
| `/api/diagnostic/report` | GET | отчёт по сканеру | позже |
| `/ota/status` | GET | `running_name`, `running_label`, `next_name`, `next_label`, `fw_version`, `free_sketch_kb`, `can_switch` | не включать (M5) |
| `/ota` | POST | загрузка образа | не включать (M5) |
| `/ota/switch` | POST | переключение слота | не включать (M5) |
| `/api/system/ota` | POST | загрузка OTA образа (подписанный, проверка целевого устройства) | M5 |
| `/api/system/ota-status` | GET | статус OTA: `running_name`, `running_label`, `next_name`, `next_label`, `fw_version`, `can_switch` | M5 |
| `/api/system/ota/switch` | POST | переключение OTA слота и перезагрузка | M5 |
| `/api/system/emergency` | POST | переключение на аварийную прошивку (factory) | M5 |
| `/reboot` | GET | перезагрузка платы | позже |

## Этап A — что реализуется

1. `/` — портал из 1.7.5 без перерисовки; в раздел «Сеть» → «Wi-Fi и адресация» вшит самодостаточный HTML.
2. `/status` — версия и состояние платы (шапка, боковая панель). Нет данных → `—`, никогда не подменяется нулём.
3. `/api/config` — текущий `wifi_ssid` и флаг `wifi_password_set` (сам пароль не отдаётся).
4. `/scan` — список Wi-Fi сетей (`ssid`, `rssi`, `encryption`), до 20 элементов.
5. `/save?format=json` — приём `wifi_ssid` + `wifi_password` из формы `formNetWifi` (`application/x-www-form-urlencoded`), сохранение, попытка подключения к домашней сети, ответ `{"ok":true,"restarting":true}`.
6. `/api/ap` — состояние точки доступа (`active`, `ssid`, `ip`, `sta_connected`, `allowed`, `failures`).

Разделы, для которых в плате ещё нет данных, остаются в меню, но кнопки неактивны и есть подпись «Ещё не сделано». Никаких выдуманных значений: нет данных — «—».

## Поведение Wi-Fi (раздел 7 AGENTS.md)

- Чистая плата → точка доступа `DeyeHub-XXXX` (WPA2, `12345678`), страница открывается без пароля.
- При сохранении неверного пароля или SSID: точка доступа **не пропадает**, в форме видна причина ошибки,Accessible AP остаётся доступной.
- При успешном подключении к домашней сети точка доступа гаснет.

## Этап B — что реализуется следующим релизом

1. Сохранение `inverter_ip` и `inverter_sn` через `/save?format=json`.
2. Опрос инвертора только на чтение, `/api/live` с именами полей из 1.7.5.
3. «Обзор» и «Состояние устройства» показывают настоящие значения; «Связь с Deye» показывает причину ошибки.

## Ограничения

- Записи в инвертор нет. Элементы портала, которые что-то пишут в инвертор, убраны.
- OTA не включается (этап M5, нужна подпись).
- Пароли и Wi-Fi пароль через API обратно не отдаются (`wifi_password_set`, `logger_http_pass_set` — только флаги).
- Проверки CI не отключаются.
