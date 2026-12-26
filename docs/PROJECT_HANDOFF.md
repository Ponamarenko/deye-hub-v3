# PROJECT HANDOFF - Deye Hub v3

## Current Status

**Branch:** `feat/core-development`
**Version:** v3.0.0-dev.1
**Milestone:** M0 - Основание и ядро (Completed)

## Test Results

All 45 tests pass with `-fsanitize=address,undefined`:

| Test Suite | Tests | Passed | Failed |
|------------|-------|--------|--------|
| LinkFSM | 6 | 6 | 0 |
| Store | 9 | 9 | 0 |
| LinkFactory | 10 | 10 | 0 |
| Scheduler (deterministic) | 12 | 12 | 0 |
| Lsw5Simulator ASan | 8 | 8 | 0 |
| **Total** | **45** | **45** | **0** |

## Implemented Components

### Scheduler (`deye_core/scheduler/`)
- Deterministic `tick(now_ms)` interface (no OS threading)
- Priority-based request queue
- Request cancel/cancel-all
- Statistics (success rate, execution time)
- Thread-safe with `std::mutex`

### LinkFactory (`deye_core/link/link_factory.*`)
- `solarman_v5` → creates `LinkFsm` object
- Reserved types (ModbusRTU, ModbusTCP, Bluetooth, HTTP, WebSocket) → throws `std::invalid_argument` (explicit error, not nullptr)
- `get_available_link_types()`, `get_link_type_description()`, `is_link_type_supported()`

### LSWS Simulator (`sim/lsw5_simulator.*`)
- Memory-safe access with `memcpy` for ASan/UBsan
- Overflow protection for frame counters
- Frame size validation (max 65535)
- Scenario name validation (1-100 chars)
- Nullptr handling in safe access methods

## Next Steps

1. Update `docs/PROJECT_HANDOFF.md` with each change
2. Run CI checks before merging to `main`
3. Implement `TransportFactory` placeholder (SolarmanV5)
4. Implement `deye_hal` hardware abstraction layer

## Known Issues / Limitations

- Scheduler test expectations had incorrect hex-to-decimal values (0x1001=4097, ×2=8194)
- Synchronous processing results in 0ms execution time (not a bug, test adjusted)

## Technical Decisions

- No OS threading in core components (D1, D3 from conversation context)
- LinkFactory returns explicit error for reserved types, not nullptr
- Test files use proper include paths and lambda capture
- No secrets in code (no IP, MAC, serial numbers)
