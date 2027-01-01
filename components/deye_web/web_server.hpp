#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "config.hpp"
#include "store/store.hpp"

namespace deye_hal {
class WiFiManager;
}

namespace deye_web {

// Lightweight HTTP + WebSocket server for the local web UI.
// Runs on a single FreeRTOS task; all endpoints are read-only (GET/WebSocket).
// Auth (password set/change/login) is backed by deye_config::IConfigStore
// (NVS on the board, in-memory in tests) — no stub password in RAM.
class WebServer {
public:
    WebServer();
    ~WebServer();

    // Start the server on a given port (default 80 — standard HTTP port,
 // used by the setup page in AP mode).
    // Store and config_store pointers are non-owning; caller keeps them alive.
    // config_store must not be null and must be initialized before start().
    // Returns 0 on success, non-zero on failure.
    int start(deye::Store* store, deye_config::IConfigStore* config_store,
              uint16_t port = 80);

    // Stop the server.
    void stop();

    // True while the server is running.
    bool is_running() const;

    // Send a Store snapshot to all connected WebSocket clients.
    void broadcast_registers();

    // Set the Wi-Fi manager (non-owning). Used by /api/wifi/* endpoints.
    void set_wifi_manager(deye_hal::WiFiManager* wifi_manager);

    // Called from HTTP handler thread when new Wi-Fi credentials are saved.
    // main uses it to notify the wifi_provisioning automaton.
    void set_credentials_saved_callback(std::function<void()> cb);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace deye_web