# Link Management

Core components for link management, protocols, and retry policies.

## Components

- `link_fsm.hpp` - Link state machine
- `retry_policy.hpp` - Retry policy with exponential backoff
- `transport_budget.hpp` - Transport budget control
- `logger_identity.hpp` - Logger identity management
- `rescan_policy.hpp` - Rescan policy management

## Architecture

```
Link FSM
├── Connected
├── Disconnected
├── Connecting
└── Error
```

## Usage

```cpp
#include "link_fsm.hpp"
#include "retry_policy.hpp"

auto retry_policy = std::make_shared<RetryPolicy>();
auto link_fsm = std::make_shared<LinkFsm>(retry_policy);
```