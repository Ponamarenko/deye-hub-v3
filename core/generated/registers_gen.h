// Generated from registers/registers.csv by tools/gen_registers.py
// DO NOT EDIT BY HAND.
#pragma once

#include <cstddef>
#include <cstdint>

namespace deye::registers {

enum class RegType : uint8_t { kU16, kS16, kU32LE, kU32BE, kU64LE, kU64BE, kASCII };
enum class RegAccess : uint8_t { kReadOnly, kReadWrite };
enum class Confidence : uint8_t { kConfirmed, kAppMap, kUnknown };

struct RegDescriptor {
  uint16_t address;
  const char* name;
  RegType type;
  uint16_t count;
  double scale;
  const char* unit;
  RegAccess access;
  const char* profile;
  const char* source;
  Confidence confidence;
  const char* notes;
};

inline constexpr RegDescriptor kRegisters[] = {

  {0x0000, "device_type", RegType::kU16, 1, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "0x0003 or 0x0300 = single-phase hybrid"},
  {0x0003, "serial", RegType::kASCII, 5, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Registers 3-7 ASCII words"},
  {0x003B, "status", RegType::kU16, 1, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "0 standby,1 self-test,2 normal,3 alarm,4 fault"},
  {0x0046, "battery_charge_today", RegType::kU16, 1, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x0047, "battery_discharge_today", RegType::kU16, 1, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x0048, "battery_charge_total", RegType::kU32LE, 2, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Low word first"},
  {0x004A, "battery_discharge_total", RegType::kU32LE, 2, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Low word first"},
  {0x004C, "grid_import_today", RegType::kU16, 1, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x004D, "grid_export_today", RegType::kU16, 1, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x004E, "grid_import_total", RegType::kU32LE, 2, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Combined from 0x004E (low) and 0x0050 (high); 0x4F is grid frequency. Single entry per profile."},
  {0x004F, "grid_freq_hz", RegType::kU16, 1, 0.01, "Hz", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x0051, "grid_export_total", RegType::kU32LE, 2, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Low word first"},
  {0x0054, "load_today", RegType::kU16, 1, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x0055, "load_total", RegType::kU32LE, 2, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Low word first"},
  {0x005A, "dc_temp_c", RegType::kS16, 1, 0.1, "°C", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "(raw - 1000) * 0.1"},
  {0x005B, "ac_temp_c", RegType::kS16, 1, 0.1, "°C", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "(raw - 1000) * 0.1"},
  {0x0060, "pv_total_kwh", RegType::kU32LE, 2, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Low word first"},
  {0x0065, "alarm_mask", RegType::kU32LE, 2, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Bitmask W01.."},
  {0x0067, "fault_mask", RegType::kU64LE, 4, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Bitmask F01.."},
  {0x006C, "pv_today_kwh", RegType::kU16, 1, 0.1, "kWh", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x006D, "pv1_v", RegType::kU16, 1, 0.1, "V", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x006E, "pv1_a", RegType::kU16, 1, 0.1, "A", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x006F, "pv2_v", RegType::kU16, 1, 0.1, "V", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x0070, "pv2_a", RegType::kU16, 1, 0.1, "A", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x0071, "pv3_v", RegType::kU16, 1, 0.1, "V", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Model has 3 MPPT inputs; PV3 present"},
  {0x0072, "pv3_a", RegType::kU16, 1, 0.1, "A", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "PV3 current"},
  {0x0096, "grid_voltage_v", RegType::kU16, 1, 0.1, "V", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x009C, "load_voltage_v", RegType::kU16, 1, 0.1, "V", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00A6, "gen_power_w", RegType::kU16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Generator power"},
  {0x00A9, "grid_power_w", RegType::kS16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale may be ×10 on some models; keep app-map until confirmed"},
  {0x00AC, "ct_power_w", RegType::kS16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale may be ×10 on some models; keep app-map until confirmed"},
  {0x00AF, "inverter_power_w", RegType::kS16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "+ discharge, - charge"},
  {0x00B2, "load_power_w", RegType::kS16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale may be ×10 on some models; keep app-map until confirmed"},
  {0x00B6, "battery_temp_c", RegType::kS16, 1, 0.1, "°C", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "(raw - 1000) * 0.1"},
  {0x00B7, "battery_voltage_v", RegType::kU16, 1, 0.01, "V", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00B8, "battery_soc", RegType::kU16, 1, 1, "%", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00BA, "pv1_power_w", RegType::kS16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00BB, "pv2_power_w", RegType::kS16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00BC, "pv3_power_w", RegType::kS16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "PV3 power"},
  {0x00BD, "battery_status", RegType::kU16, 1, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kUnknown, "No mapping in app card; status computed from battery_power sign instead"},
  {0x00BE, "battery_power_w", RegType::kS16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "+ discharge, - charge"},
  {0x00BF, "battery_current_a", RegType::kS16, 1, 1, "A", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Scale not confirmed (0.01 or 0.1 A by model); kept raw"},
  {0x00CE, "zero_export_w", RegType::kU16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Settings block"},
  {0x00D2, "max_charge_a", RegType::kU16, 1, 1, "A", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00D3, "max_discharge_a", RegType::kU16, 1, 1, "A", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00D9, "shutdown_soc", RegType::kU16, 1, 1, "%", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00DA, "restart_soc", RegType::kU16, 1, 1, "%", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00E5, "grid_charge_start_soc", RegType::kU16, 1, 1, "%", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00E6, "grid_charge_a", RegType::kU16, 1, 1, "A", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00E7, "generator_charge", RegType::kU16, 1, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00E8, "grid_charge", RegType::kU16, 1, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00F3, "energy_pattern", RegType::kU16, 1, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "0 battery_first, 1 load_first"},
  {0x00F4, "work_mode", RegType::kU16, 1, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "0 selling_first, 1 zero_export_to_load, 2 zero_export_to_ct"},
  {0x00F5, "max_sell_w", RegType::kU16, 1, 1, "W", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x00F8, "tou_enabled", RegType::kU16, 1, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, "Bit 0"},
  {0x0138, "bms_pack_voltage_1", RegType::kU16, 1, 0.01, "V", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x0139, "bms_pack_voltage_2", RegType::kU16, 1, 0.0, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale not confirmed"},
  {0x013A, "bms_pack_current_1", RegType::kS16, 1, 0.0, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale not confirmed"},
  {0x013B, "bms_pack_current_2", RegType::kS16, 1, 0.0, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale not confirmed"},
  {0x013C, "bms_pack_temp_1", RegType::kS16, 1, 0.0, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale not confirmed"},
  {0x013D, "bms_pack_temp_2", RegType::kS16, 1, 0.0, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale not confirmed"},
  {0x013E, "bms_pack_soc_1", RegType::kU16, 1, 1, "%", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale not confirmed"},
  {0x013F, "bms_pack_soc_2", RegType::kU16, 1, 1, "%", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale not confirmed"},
  {0x0140, "bms_pack_soh", RegType::kU16, 1, 1, "%", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kConfirmed, ""},
  {0x0141, "bms_pack_cycles", RegType::kU32LE, 2, 1, "", RegAccess::kReadOnly, "lp1", "owner_app", Confidence::kAppMap, "Scale not confirmed"},
};

inline constexpr size_t kRegisterCount = sizeof(kRegisters) / sizeof(kRegisters[0]);

inline const RegDescriptor* find(uint16_t address, const char* profile = "lp1") {
  for (size_t i = 0; i < kRegisterCount; ++i) {
    const bool profile_match = (profile == nullptr) || (kRegisters[i].profile[0] == profile[0] && kRegisters[i].profile[1] == profile[1]);
    if (kRegisters[i].address == address && profile_match) return &kRegisters[i];
  }
  return nullptr;
}

}  // namespace deye::registers

