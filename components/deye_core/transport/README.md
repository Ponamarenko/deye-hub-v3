# Transport Layer

Protocol-independent transport layer for Deye Hub v3.

## Components

- `transport.hpp` - Main transport interface
- `transport_factory.hpp` - Transport factory
- `solarman_v5_transport.hpp` - Solarman V5 transport implementation
- `modbus_rtu_transport.hpp` - Modbus RTU transport implementation

## Architecture

```
Transport (Interface)
├── Solarman V5 Transport
├── Modbus RTU Transport
└── Transport Factory
```

## Usage

```cpp
#include "transport.hpp"

auto transport = TransportFactory::create(TransportType::SolarmanV5, config);
transport->connect();
auto result = transport->send_request(request);
```