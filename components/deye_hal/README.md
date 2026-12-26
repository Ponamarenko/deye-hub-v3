# Deye HAL

Hardware Abstraction Layer for ESP-IDF.

## Components

- `network/` - Network socket operations
- `storage/` - NVS (Non-Volatile Storage) operations
- `time/` - Time and clock functions
- `logging/` - Logging system

## Rules

- ESP-IDF only
- No business logic
- Platform-specific implementations
- Error handling through exceptions