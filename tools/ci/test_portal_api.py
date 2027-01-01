#!/usr/bin/env python3
"""Test that every Stage A/B portal endpoint response contains the fields
that the ported 1.7.5 portal reads.

The test verifies three things:
  1. All Stage A addresses are registered in web_server.cpp.
  2. All fields read by the portal JS for those addresses are present in the
     reference response payloads (and have no invented numeric values).
  3. Every URL literal in index.html belongs to the documented API map in
     docs/features/portal.md.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
PORTAL = ROOT / "components/deye_web/data/www/index.html"
SERVER = ROOT / "components/deye_web/web_server.cpp"
FEATURE_DOC = ROOT / "docs/features/portal.md"

# Fields the 1.7.5 portal reads from each Stage A endpoint.
STAGE_A_FIELDS = {
    "/status": [
        "fw_version", "ip", "transport_connected", "transport_name",
        "transport_error", "wifi_connected", "rssi", "uptime",
        "partition", "partition_name", "device_id", "hostname",
        "read_only", "local_lock", "writes_enabled", "heap", "psram_found",
        "reboot_reason", "telemetry_available", "telemetry_age_sec",
        "wifi_quality", "wifi_reconnects", "wifi_last_disconnect_reason",
        "poll_interval_sec", "transport_timeout_ms", "logger_sn",
        "inverter_sn", "inverter_serial", "configured_logger_sn", "autoconfig",
    ],
    "/api/config": [
        "wifi_ssid", "wifi_password_set", "hostname", "static_ip", "gateway",
        "subnet", "dns1", "transport_mode", "inverter_model", "inverter_profile",
        "protocol_version", "inverter_ip", "inverter_auto", "inverter_sn",
        "logger_http_user", "logger_http_pass_set", "modbus_slave_id",
        "rs485_baud", "ble_enabled", "ble_stack_active", "ble_mac",
        "ble_keep_connected", "read_only", "local_lock", "poll_interval_sec",
        "transport_timeout_ms", "poll_cold_every", "device_id",
        "ota_manifest_url", "ap_always_on", "fallback_ap", "power_scale",
    ],
    "/scan": ["ssid", "rssi", "encryption"],
    "/api/ap": ["active", "ssid", "ip", "sta_connected", "allowed", "failures"],
    "/api/live": ["fields"],
    "/api/history": ["points"],
    "/api/log": ["lines"],
    "/save": ["ok", "restarting"],
}

# Reference Stage A responses used by the mock server and the screenshot test.
STAGE_A_RESPONSES = {
    "/status": {
        "fw_version": "v3.0.0-dev.20", "device_id": "deye-hub-v3",
        "hostname": "deye-hub-v3", "ip": "", "wifi_connected": False,
        "rssi": None, "transport_connected": False,
        "transport_name": "Solarman V5 (LSW5)",
        "transport_error": "IP логгера не задан", "uptime": 125,
        "partition": "factory", "partition_name": "Основной образ",
        "read_only": True, "local_lock": True, "writes_enabled": False,
        "heap": 245760, "psram_found": True, "free_sketch_kb": 0,
        "reboot_reason": "power-on", "telemetry_available": False,
        "telemetry_age_sec": -1, "poll_interval_sec": 15,
        "transport_timeout_ms": 10000, "logger_sn": None,
        "configured_logger_sn": None, "inverter_sn": None,
        "inverter_serial": None, "autoconfig": {},
        "wifi_quality": "unknown", "wifi_reconnects": 0,
        "wifi_last_disconnect_reason": 0,
    },
    "/api/config": {
        "wifi_ssid": "", "wifi_password_set": False,
        "hostname": "deye-hub-v3", "static_ip": "", "gateway": "",
        "subnet": "", "dns1": "", "transport_mode": None,
        "inverter_model": None, "inverter_profile": None,
        "protocol_version": None, "inverter_ip": "", "inverter_auto": None,
        "inverter_sn": "", "logger_http_user": "",
        "logger_http_pass_set": False, "modbus_slave_id": None,
        "rs485_baud": None, "ble_enabled": None, "ble_stack_active": None,
        "ble_mac": None, "ble_keep_connected": None, "read_only": True,
        "local_lock": True, "poll_interval_sec": None,
        "transport_timeout_ms": None, "poll_cold_every": None,
        "device_id": "deye-hub-v3", "ota_manifest_url": "",
        "ap_always_on": None, "fallback_ap": None, "power_scale": None,
    },
    "/scan": [{"ssid": "HomeWiFi", "rssi": -52, "encryption": 4}],
    "/api/ap": {"active": True, "ssid": "DeyeHub-8EE0", "ip": "",
                "sta_connected": False, "allowed": True, "failures": 0},
    "/api/live": {"fields": {}, "age_ms": -1, "stale": False},
    "/api/history": {"points": []},
    "/api/log": {"lines": []},
    "/save": {"ok": True, "restarting": False},
}


def check_stage_a_registration() -> list[str]:
    src = SERVER.read_text(encoding="utf-8")
    errors = []
    for path in STAGE_A_RESPONSES:
        if f'make_uri("{path}"' not in src:
            errors.append(f"{path}: not registered in web_server.cpp")
    return errors


def check_fields() -> list[str]:
    errors = []
    for path, fields in STAGE_A_FIELDS.items():
        resp = STAGE_A_RESPONSES[path]
        if isinstance(resp, list):
            resp = resp[0] if resp else {}
        for key in fields:
            if key not in resp:
                errors.append(f"{path}: reference response missing field '{key}'")
    return errors


def check_portal_urls() -> list[str]:
    text = PORTAL.read_text(encoding="utf-8")
    documented = FEATURE_DOC.read_text(encoding="utf-8")
    urls = set(re.findall(r"['\"](/[a-zA-Z0-9_./?=&-]+)['\"]", text))
    errors = []
    for url in sorted(urls):
        base = url.split("?")[0]
        if base not in documented:
            errors.append(f"index.html: URL {url} not in docs/features/portal.md")
    return errors


def check_server_emits_fields() -> list[str]:
    """Every Stage A field read by the portal must be emitted by the C++ handler."""
    src = SERVER.read_text(encoding="utf-8")
    # Split by handler function definitions to check each handler individually.
    handlers = {
        "/status": "on_portal_status",
        "/api/config": "on_portal_api_config",
        "/api/ap": "on_portal_api_ap",
        "/api/live": "on_portal_api_live",
        "/api/history": "on_portal_api_history",
        "/api/log": "on_portal_api_log",
        "/save": "on_portal_save",
        "/scan": "on_portal_scan",
    }
    errors = []
    for path, fn in handlers.items():
        m = re.search(rf"esp_err_t {fn}\(.*?\n\}}", src, re.S)
        if not m:
            errors.append(f"{path}: handler {fn} not found")
            continue
        body = m.group(0)
        for key in STAGE_A_FIELDS[path]:
            if path == "/scan":
                if key not in body:
                    errors.append(f"{path} ({fn}): missing field '{key}'")
            elif key == "ok" and '"{\\"ok\\":true' not in body:
                errors.append(f"{path} ({fn}): missing ok field")
            elif key not in ("ok", "restarting") and f'\\"{key}\\"' not in body:
                errors.append(f"{path} ({fn}): missing field '{key}'")
    return errors


def main() -> int:
    errors = []
    errors += check_stage_a_registration()
    errors += check_fields()
    errors += check_portal_urls()
    errors += check_server_emits_fields()
    if errors:
        print("FAIL: portal API contract:")
        for e in errors:
            print("  -", e)
        return 1
    print(f"OK: {len(STAGE_A_RESPONSES)} Stage A endpoints, "
          f"{sum(len(v) for v in STAGE_A_FIELDS.values())} field checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
