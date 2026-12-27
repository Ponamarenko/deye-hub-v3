# Request Scheduler

Priority-based request scheduler for Deye Hub v3.

## Components

- `scheduler.hpp` - Main scheduler interface
- `request.hpp` - Request definition with priority
- `priority_queue.hpp` - Priority queue implementation

## Architecture

```
Scheduler
├── Request Queue (priority-based)
├── Execution Thread
└── Rate Limiting
```

## Usage

```cpp
#include "scheduler.hpp"

auto scheduler = std::make_shared<Scheduler>();
scheduler->add_request(Request(0x0001, Priority::High));
scheduler->start();
```