#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace deye {

class Store;

// Lightweight HTTP + WebSocket server for the local web UI.
// Runs on a single FreeRTOS task; all endpoints are read-only (GET/WebSocket).
class WebServer {
public:
    WebServer();
    ~WebServer();

    // Start the server on a given port (default 8765 — non-standard, no root required,
    // chosen to avoid conflicts with common services and port scanners).
    // Store pointer is non-owning; caller keeps it alive.
    // Returns 0 on success, non-zero on failure.
    int start(Store* store, uint16_t port = 8765);

    // Stop the server.
    void stop();

    // True while the server is running.
    bool is_running() const;

    // Send a Store snapshot to all connected WebSocket clients.
    void broadcast_registers();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace deye
