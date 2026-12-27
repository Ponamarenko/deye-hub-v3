# PROJECT HANDOFF - Deye Hub v3

## Current Status

**Branch:** `feat/core-development`
**Version:** v3.0.0-dev.1
**Milestone:** M0 - Основание и ядро (core host-verified)

## Test Results

Host test suite built against GoogleTest 1.15 with GCC 14.2.0:

```bash
cmake -S tests/host -B build/host -DCMAKE_CXX_FLAGS="-std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build/host -j4
ctest --test-dir build/host --output-on-failure
```

Core (`components/deye_core/`) and simulator (`sim/`) translation units are compiled with
`-fno-exceptions -fno-rtti -Wall -Wextra -Werror` via per-source `COMPILE_OPTIONS`
(GoogleTest translation units keep exceptions/RTTI).

**13/13 CTest suites passed, 107/107 GoogleTest cases passed, ASan/UBSan clean.**

| Test Suite | Cases |
|------------|-------|
| LinkFSM | 6 |
| LinkFactory | 9 |
| Store | 9 |
| Scheduler | 8 |
| SchedulerDeterministic | 12 |
| Transport | 4 |
| Lsw5Simulator | 11 |
| Lsw5SimulatorASan | 8 |
| Retry | 7 |
| Budget | 7 |
| RegisterMap | 10 |
| V5Frames | 8 |
| Survey | 8 |
| **Total** | **107** |

CI checks: `python3 tools/ci/run_all.py` (structure, secrets, version) and
`python3 tools/ci/selftest.py` (3/3) both pass.

## Implemented Components

### Scheduler (`deye_core/scheduler/`)
- Deterministic `tick(now_ms)` / `process_requests(now_ms)` interface; no OS threading, mutexes or `std::chrono`
- Priority-based request queue (`SchedulerError` enum returns, no exceptions)
- Request cancel / cancel-all; statistics (success rate, average execution time)
- `Request` / `RequestResult` state transitions with explicit `now_ms` timestamps

### Store (`deye_core/store/`)
- `RegisterValue` with `Quality`, typed `get_value<T>()`
- `Store` register map and `StoreSnapshot` create/restore

### Link (`deye_core/link/`)
- `LinkFsm` C-style callback interface, `RetryPolicy` with deterministic jitter,
  `TransportBudget` byte/request limits, `RescanPolicy`
- `LinkFactory::create_link()` returns `LinkCreationResult` (error value, no exceptions);
  only `LinkType::SolarmanV5` is implemented, `ModbusRTU` and `BleWible` return `NotImplemented`
- `ILink` / `SolarmanV5Link` with structural V5 request builder and response parser,
  transport budget guard and `RequestResult` reporting

### Transport (`deye_core/transport/`)
- `TransportFactory` placeholder (returns `nullptr` for SolarmanV5 and ModbusRTU)

### LSWS Simulator (`sim/lsw5_simulator.*`)
- `start()` / `stop()` / `is_running()` state, scenario replay, frame counters
- `memcpy`-based safe field accessors for ASan/UBSan, overflow protection (max 65535-byte frame),
  scenario name validation (1-100 chars), nullptr-safe access
- Destructor detaches callbacks before final `stop()` to avoid use-after-free in test fixtures

## Next Steps

1. Replace the structural `SolarmanV5Link` framing with a verified Solarman V5 14-byte header,
   CRC16 and Modbus payload codec, validated against recorded device frames
2. Implement `IStream` / `deye_hal` TCP transport and connect `SolarmanV5Link::send_frame()`
3. Run host tests in CI and merge `feat/core-development` via Pull Request
4. Implement `deye_services` on top of the verified link/scheduler/store API

## Known Issues / Limitations

- `SolarmanV5Link` frame build/parse is structural only: the current CRC is a simple checksum stub
  and does not decode Modbus register values. It is not ready for live inverter communication.
- `TransportFactory` is a placeholder returning `nullptr`.
- `cancel_all_requests()` marks requests cancelled with timestamp `0` because the core has no clock source;
  HAL should supply a timestamp if cancellation latency is needed.
- No hardware validation has been performed; no flash, no Modbus writes, no MQTT/BLE/RS485/history code.
- `tools/ci/check_secrets.py` skips `tools/ci/selftest.py` because the self-test embeds synthetic
  secret-like literals; CI checks accept an optional root path argument for self-testing.

## Technical Decisions

- No OS threading, mutexes or chrono in `deye_core`; HAL drives `tick(now_ms)` in a single-threaded context
- Error-value returns (`SchedulerError`, `LinkCreationResult`, `bool` on frame hot path) instead of exceptions
- C-style function pointers/callbacks for link events; no RTTI in core or simulator
- Per-source hardened flags in `tests/host/CMakeLists.txt` so GTest can still use exceptions/RTTI
- Deterministic jitter in `RetryPolicy` (no `<random>`)

## Work Log

- **2026-12-27** — Completed host-verified core and SolarmanV5 link skeleton:
  fixed `RequestResult::execution_time_ms` and `mark_*`/`now_ms` mismatches in `Scheduler`,
  fixed relative include in `solarman_v5_link.hpp`, added `Config`/`Limits` constructors,
  wired `SolarmanV5Link` into `test_survey`, removed `-Werror` warnings across core/sim/tests,
  added per-source `-fno-exceptions -fno-rtti -Wall -Wextra -Werror`,
  fixed simulator `running_` state and destructor callback use-after-free (ASan),
  aligned retry jitter expectations, registered all 13 suites in CTest (107 cases, ASan/UBSan clean),
  and fixed CI check self-testing (`tools/ci/run_all.py`, `tools/ci/selftest.py` green).
- **2026-12-27** — Published `Ponamarenko/deye-hub-v3` and merged PR #1
  (`4cb567e`) into `main`; fixed broken YAML in `.github/workflows/release.yml`
  (unindented heredoc block) via `fix/release-workflow` PR: release workflow now validates
  tag/version, runs CI checks and hardened host tests before publishing a source archive
  pre-release (no firmware image until M1).
- **2026-12-27** — Fixed invalid `${{ contains(VERSION, '-') }}` expression in `release.yml`
  (`VERSION` is a shell variable, not a GitHub context) via `fix/release-expression`;
  switched `is_pre_release` detection to shell condition, bumped `actions/setup-python@v5`,
  validated both workflows with `actionlint` (0 issues).
