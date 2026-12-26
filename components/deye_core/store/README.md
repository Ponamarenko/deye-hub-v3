# Data Store

Data storage with quality indicators for Deye Hub v3.

## Components

- `store.hpp` - Main store interface
- `register_value.hpp` - Register value with quality indicators
- `store_snapshot.hpp` - Store snapshot functionality

## Architecture

```
Store
├── Register Values (with quality)
├── Snapshots
└── Quality Indicators
```

## Usage

```cpp
#include "store.hpp"

auto store = std::make_shared<Store>();
store->set_register_value(0x0001, 123.45f, Quality::Good);
auto snapshot = store->create_snapshot();
```