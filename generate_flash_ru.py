#!/usr/bin/env python3
import csv
import pathlib
import sys

ROOT = pathlib.Path(".")
version = "v3.0.0-dev.23"

rows = []
with open(ROOT / "partitions.csv", encoding="utf-8") as f:
    for line in f:
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [p.strip() for p in line.split(",")]
        if len(parts) < 6:
            continue
        rows.append({
            "name": parts[0],
            "type": parts[1],
            "subtype": parts[2],
            "offset": parts[3],
            "size": parts[4],
            "flags": parts[5] if len(parts) > 5 else "",
        })

def addr_str(off):
    return f"0x{int(off, 16):X}"

def size_str(sz):
    return f"0x{int(sz, 16):X}"

lines = []
lines.append("# Инструкция по прошивке Deye Hub v3")
lines.append("")
lines.append("Версия: " + version)
lines.append("")
lines.append("Прошивка предварительная (pre-release), приёмка на железе не выполнена.")
lines.append("Установку на плату выполняет владелец вручную через Flash Download Tool по USB.")
lines.append("")
lines.append("## Параметры прошивки (из partitions.csv и sdkconfig.defaults)")
lines.append("")
lines.append("Чип: ESP32-S3, режим записи: DIO, частота: 40 МГц, размер флеш: 16 МБ.")
lines.append("Эти значения берутся из `sdkconfig.defaults` и не меняются вручную.")
lines.append("Для первых образов — DIO и 40 МГц; переход на QIO/80 МГц только после проверки на плате.")
lines.append("")
lines.append("## Таблица разделов (Stage 1: OTA + аварийная прошивка)")
lines.append("")
lines.append("| Раздел | Тип | Подтип | Адрес | Размер |")
lines.append("|--------|-----|--------|-------|--------|")
for r in rows:
    name = r["name"]
    typ = r["type"]
    subtype = r["subtype"]
    offset = addr_str(r["offset"])
    size = size_str(r["size"])
    lines.append(f"| {name} | {typ} | {subtype} | {offset} | {size} |")
lines.append("")
lines.append("> **Важно:** аварийная прошивка находится в разделе `factory` (адрес `0x20000`, 2 МБ).")
lines.append("> Основная прошивка загружается в `ota_0` (адрес `0x220000`, 3 МБ) или `ota_1` (адрес `0x520000`, 3 МБ).")
lines.append("> Выбор активного раздела управляется `otadata` (адрес `0xF000`).")
lines.append("")
lines.append("## Ассеты релиза (ровно 6 файлов)")
lines.append("")
lines.append("1. `deye-hub-v3-" + version + "-full.bin` — полный образ, адрес `0x0`")
lines.append("2. `bootloader.bin` — адрес `0x0`")
lines.append("3. `partition-table.bin` — адрес `0x8000`")
lines.append("4. `USB_RECOVERY.zip` — `bootloader.bin`, `partition-table.bin`, `ota_data_initial.bin`, `emergency.bin`, `app.bin`, `ADDRESSES.txt`")
lines.append("5. `deye-hub-v3-" + version + "-src.tar.gz` — исходники")
lines.append("6. `FLASH_RU.md` — эта инструкция")
lines.append("")
lines.append("## Способ 1 (рекомендуется): один файл, адрес 0x0")
lines.append("")
lines.append("1. Подключите плату ESP32-S3 SuperMini по USB.")
lines.append("2. Запустите Flash Download Tool.")
lines.append("3. Выберите чип ESP32S3, режим DIO, 40 МГц, 16 МБ.")
lines.append("4. Загрузите `deye-hub-v3-" + version + "-full.bin` по адресу `0x0`.")
lines.append("5. Нажмите START, дождитесь FINISH, нажмите RESET на плате.")
lines.append("6. Подключите телефон к точке доступа `DeyeHub-XXXX` (пароль `12345678`, WPA2-PSK).")
lines.append("7. Откройте в браузере адрес точки доступа (порт 80).")
lines.append("8. Введите данные домашней сети и сохраните.")
lines.append("")
lines.append("## Точка доступа Wi-Fi")
lines.append("")
lines.append("Имя сети: `DeyeHub-XXXX` (XXXX — последние 4 символа MAC платы, заглавные).")
lines.append("Пароль: `12345678` (WPA2-PSK).")
lines.append("Адрес в браузере: `http://192.168.4.1` (порт 80).")
lines.append("")
lines.append("### Команды для терминала (для опытных)")
lines.append("")
lines.append("Замените `COM7` на реальный COM-порт платы в Диспетчере устройств Windows.")
lines.append("")
lines.append("**Мониторинг порта (вывод лога платы):**")
lines.append("```")
lines.append("python -m serial.tools.miniterm COM5 115200")
lines.append("```")
lines.append("")
lines.append("**Сохранить лог в текстовый файл:**")
lines.append("```")
lines.append("python -m serial.tools.miniterm COM5 115200 > bootlog.txt")
lines.append("```")
lines.append("")
lines.append("**Стереть всё в плате (перед первой прошивкой или при смене таблицы разделов):**")
lines.append("```")
lines.append("python -m esptool --chip esp32s3 --port COM7 erase_flash")
lines.append("```")
lines.append("")
lines.append("**Записать новую прошивку (один файл, адрес 0x0):**")
lines.append("```")
full_name = "deye-hub-v3-" + version + "-full.bin"
lines.append("python -m esptool --chip esp32s3 --port COM7 -b 460800 --before default_reset --after hard_reset write_flash --flash_mode dio --flash_size 16MB --flash_freq 40m 0x0 " + full_name)
lines.append("```")
lines.append("")
lines.append("**Внимание:** размер флеш (`--flash_size`) должен совпадать с реальной платой (наша сборка — 16 МБ).")
lines.append("")
lines.append("## Способ 2 (отдельные образы, для восстановления)")
lines.append("")
lines.append("Файлы из `USB_RECOVERY.zip` прошиваются по адресам из `ADDRESSES.txt` (генерируется из `partitions.csv`):")
lines.append("")
for r in rows:
    if r["type"] == "app":
        lines.append(f"- `{r['name']}.bin` — адрес {addr_str(r['offset'])}")
    elif r["name"] == "otadata":
        lines.append(f"- `ota_data_initial.bin` — адрес {addr_str(r['offset'])}")
    elif r["name"] == "phy_init":
        lines.append(f"- `phy_init.bin` — адрес {addr_str(r['offset'])}")
lines.append("")
lines.append("Те же шаги: ESP32-S3, DIO, 40 МГц, START, FINISH, RESET.")
lines.append("")
lines.append("## Если что-то пошло не так")
lines.append("")
lines.append("- Повторите BOOT+RESET и перепрошейте.")
lines.append("- Вернитесь на предыдущий релиз v3: его `USB_RECOVERY.zip`, перед заливкой нажмите ERASE.")
lines.append("- Нет сети `DeyeHub-XXXX` — перезагрузите плату и подождите минуту.")
lines.append("")
lines.append("## Ограничения этой сборки")
lines.append("")
lines.append("- Веб-интерфейс на порту 80.")
lines.append("- Запись в инвертор, MQTT, Home Assistant, BLE, RS485 и история на плате не реализованы.")
lines.append("- Аварийная прошивка: удержание BOOT 10 с или кнопка в веб-интерфейсе.")
lines.append("- Образ не проверен на железе.")
lines.append("")
lines.append("## Контрольные суммы SHA-256")
lines.append("")
lines.append("| Файл | SHA-256 |")
lines.append("|---|---|")

(ROOT / "release").mkdir(exist_ok=True)
(ROOT / "release" / "FLASH_RU.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
print("FLASH_RU.md generated")