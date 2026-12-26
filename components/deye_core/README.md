# Deye Core

Pure C++17 core components for Deye Hub v3.

## Components

- `link/` - Link management, protocols, retry policies
- `store/` - Data storage with quality indicators
- `scheduler/` - Priority-based request scheduler
- `transport/` - Protocol-independent transport layer

## Rules

- No Arduino.h dependencies
- No ESP-IDF dependencies
- Modern C++17 features only
- Exception safety
- RAII pattern