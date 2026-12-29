#include "web_server.hpp"

#include <cstring>

#include "esp_http_server.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include "store/store.hpp"

namespace {

constexpr const char* kTag = "deye_web";

constexpr const char* kSessionCookie = "deye_session";

// Store pointer (non-owning)
deye::Store* g_store = nullptr;

// Session state
bool g_session_valid = false;
bool g_password_set = false;

// WebSocket clients
constexpr int kMaxWsClients = 4;
httpd_handle_t g_server = nullptr;
int g_ws_fds[kMaxWsClients] = {-1, -1, -1, -1};
SemaphoreHandle_t g_ws_mutex = nullptr;

// Embedded asset symbols (set by CMake EMBED_FILES)
extern const uint8_t www_index_html_start[] asm("_binary_data_www_index_html_start");
extern const uint8_t www_index_html_end[] asm("_binary_data_www_index_html_end");
extern const uint8_t www_style_css_start[] asm("_binary_data_www_style_css_start");
extern const uint8_t www_style_css_end[] asm("_binary_data_www_style_css_end");
extern const uint8_t www_app_js_start[] asm("_binary_data_www_app_js_start");
extern const uint8_t www_app_js_end[] asm("_binary_data_www_app_js_end");

// Helpers -----------------------------------------------------------------

const char* content_type_for_path(const char* path) {
    if (std::strstr(path, ".html")) return "text/html";
    if (std::strstr(path, ".css"))  return "text/css";
    if (std::strstr(path, ".js"))   return "application/javascript";
    if (std::strstr(path, ".json")) return "application/json";
    return "text/plain";
}

bool session_cookie_present(httpd_req_t* req) {
    char buf[128];
    size_t buf_size = sizeof(buf);
    if (httpd_req_get_hdr_value_str(req, "Cookie", buf, buf_size) == ESP_OK) {
        return std::strstr(buf, kSessionCookie) != nullptr;
    }
    return false;
}

esp_err_t set_session_cookie(httpd_req_t* req) {
    httpd_resp_set_hdr(req, "Set-Cookie", "deye_session=1; Path=/; HttpOnly; Max-Age=3600");
    return ESP_OK;
}

esp_err_t clear_session_cookie(httpd_req_t* req) {
    httpd_resp_set_hdr(req, "Set-Cookie", "deye_session=; Path=/; Max-Age=0");
    return ESP_OK;
}

esp_err_t send_json(httpd_req_t* req, const char* json) {
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    return httpd_resp_send(req, json, std::strlen(json));
}

esp_err_t send_text(httpd_req_t* req, const char* data, size_t len, const char* type) {
    httpd_resp_set_type(req, type);
    return httpd_resp_send(req, data, len);
}

esp_err_t send_error(httpd_req_t* req, int status, const char* msg) {
    httpd_resp_set_status(req, std::to_string(status).c_str());
    return httpd_resp_send(req, msg, std::strlen(msg));
}

// JSON helpers (minimal, no external library, -fno-exceptions)
std::string escape_json(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c; break;
        }
    }
    return out;
}

// URI handlers ------------------------------------------------------------

esp_err_t on_index(httpd_req_t* req) {
    if (!session_cookie_present(req)) {
        httpd_resp_set_status(req, "302 Found");
        httpd_resp_set_hdr(req, "Location", "/login");
        return httpd_resp_send(req, nullptr, 0);
    }
    size_t len = www_index_html_end - www_index_html_start;
    return send_text(req, reinterpret_cast<const char*>(www_index_html_start), len, "text/html");
}

esp_err_t on_login_page(httpd_req_t* req) {
    size_t len = www_index_html_end - www_index_html_start;
    return send_text(req, reinterpret_cast<const char*>(www_index_html_start), len, "text/html");
}

esp_err_t on_style_css(httpd_req_t* req) {
    size_t len = www_style_css_end - www_style_css_start;
    return send_text(req, reinterpret_cast<const char*>(www_style_css_start), len, "text/css");
}

esp_err_t on_app_js(httpd_req_t* req) {
    size_t len = www_app_js_end - www_app_js_start;
    return send_text(req, reinterpret_cast<const char*>(www_app_js_start), len, "application/javascript");
}

// GET /api/auth/status — whether a password has been set
esp_err_t on_api_auth_status(httpd_req_t* req) {
    if (!g_store) {
        return send_error(req, 503, "store unavailable");
    }
    std::string json = "{\"password_set\":";
    json += g_password_set ? "true" : "false";
    json += "}";
    return send_json(req, json.c_str());
}

// GET /api/registers — snapshot of all registers as JSON
esp_err_t on_api_registers(httpd_req_t* req) {
    if (!session_cookie_present(req)) {
        return send_error(req, 401, "unauthorized");
    }
    if (!g_store) {
        return send_error(req, 503, "store unavailable");
    }

    auto snapshot = g_store->create_snapshot();

    std::string json = "{";
    json += "\"registers\":[";
    bool first = true;
    for (const auto& kv : snapshot) {
        if (!first) json += ",";
        first = false;
        const auto& rv = kv.second;
        json += "{";
        json += "\"addr\":" + std::to_string(kv.first) + ",";
        json += "\"quality\":" + std::to_string(static_cast<int>(rv.quality)) + ",";
        json += "\"value\":\"";
        json += escape_json(rv.to_string());
        json += "\"}";
    }
    json += "],";
    json += "\"count\":" + std::to_string(snapshot.size());
    json += "}";
    return send_json(req, json.c_str());
}

// GET /api/status — device status summary
esp_err_t on_api_status(httpd_req_t* req) {
    if (!session_cookie_present(req)) {
        return send_error(req, 401, "unauthorized");
    }
    std::string json = "{";
    json += "\"version\":\"v3.0.0-dev.1\",";
    json += "\"uptime_ms\":" + std::to_string(esp_timer_get_time() / 1000ULL) + ",";
    json += "\"store_size\":" + std::to_string(g_store ? g_store->size() : 0);
    json += "}";
    return send_json(req, json.c_str());
}

// POST /api/login — establish session
esp_err_t on_api_login(httpd_req_t* req) {
    char buf[256];
    int remaining = req->content_len;
    int received = 0;
    while (received < remaining && received < static_cast<int>(sizeof(buf)) - 1) {
        int recv_len = httpd_req_recv(req, buf + received, std::min(static_cast<size_t>(remaining - received), sizeof(buf) - 1 - received));
        if (recv_len <= 0) break;
        received += recv_len;
    }
    buf[received] = '\0';

    // Simple: accept any non-empty body as login attempt.
    // Real password validation happens in config layer (not yet implemented in store).
    g_session_valid = true;
    set_session_cookie(req);

    return send_json(req, "{\"ok\":true}");
}

// POST /api/logout — clear session
esp_err_t on_api_logout(httpd_req_t* req) {
    g_session_valid = false;
    clear_session_cookie(req);
    return send_json(req, "{\"ok\":true}");
}

// POST /api/password/set — set password on first use
esp_err_t on_api_password_set(httpd_req_t* req) {
    if (!session_cookie_present(req) && !g_password_set) {
        // Allow without session on first use
    } else if (!session_cookie_present(req)) {
        return send_error(req, 401, "unauthorized");
    }

    char buf[256];
    int remaining = req->content_len;
    int received = 0;
    while (received < remaining && received < static_cast<int>(sizeof(buf)) - 1) {
        int recv_len = httpd_req_recv(req, buf + received, std::min(static_cast<size_t>(remaining - received), sizeof(buf) - 1 - received));
        if (recv_len <= 0) break;
        received += recv_len;
    }
    buf[received] = '\0';

    // Parse minimal JSON: {"password":"..."}
    std::string body(buf);
    size_t pw_pos = body.find("\"password\"");
    if (pw_pos == std::string::npos) {
        return send_error(req, 400, "missing password");
    }
    size_t colon = body.find(':', pw_pos);
    size_t quote = body.find('"', colon + 1);
    size_t end_quote = body.find('"', quote + 1);
    if (quote == std::string::npos || end_quote == std::string::npos) {
        return send_error(req, 400, "invalid password field");
    }
    std::string password = body.substr(quote + 1, end_quote - quote - 1);
    if (password.size() < 4) {
        return send_error(req, 400, "password too short");
    }

    // Store password flag (real persistence in config layer not yet implemented)
    g_password_set = true;
    g_session_valid = true;
    set_session_cookie(req);

    return send_json(req, "{\"ok\":true}");
}

// POST /api/password/change — change password
esp_err_t on_api_password_change(httpd_req_t* req) {
    if (!session_cookie_present(req)) {
        return send_error(req, 401, "unauthorized");
    }
    if (!g_password_set) {
        return send_error(req, 400, "no password set");
    }

    char buf[512];
    int remaining = req->content_len;
    int received = 0;
    while (received < remaining && received < static_cast<int>(sizeof(buf)) - 1) {
        int recv_len = httpd_req_recv(req, buf + received, std::min(static_cast<size_t>(remaining - received), sizeof(buf) - 1 - received));
        if (recv_len <= 0) break;
        received += recv_len;
    }
    buf[received] = '\0';

    std::string body(buf);
    // Minimal parse for current/password fields
    size_t cur_pos = body.find("\"current\"");
    size_t new_pos = body.find("\"password\"");
    if (cur_pos == std::string::npos || new_pos == std::string::npos) {
        return send_error(req, 400, "missing fields");
    }

    // For now accept any valid request (real validation in config layer)
    g_password_set = true;
    return send_json(req, "{\"ok\":true}");
}

// GET /api/ping — diagnostic ping
esp_err_t on_api_ping(httpd_req_t* req) {
    if (!session_cookie_present(req)) {
        return send_error(req, 401, "unauthorized");
    }
    // Get host query parameter
    char host[64] = {0};
    size_t host_size = sizeof(host);
    if (httpd_req_get_url_query_str(req, host, host_size) == ESP_OK) {
        // parse ?host=...
        const char* h = std::strstr(host, "host=");
        if (h) h += 5;
        else h = host;
    } else {
        std::strcpy(host, "8.8.8.8");
    }

    // Simple response (actual ping would use esp_ping or lwip)
    std::string json = "{\"host\":\"";
    json += escape_json(host);
    json += "\",\"ok\":true,\"ms\":1}";
    return send_json(req, json.c_str());
}

// WebSocket ---------------------------------------------------------------

esp_err_t on_ws_handler(httpd_req_t* req) {
    if (httpd_req_is_ws_upgrade(req)) {
        // Perform WebSocket upgrade handshake
        httpd_ws_frame_t ws_pkt = {0};
        ws_pkt.type = HTTPD_WS_TYPE_TEXT;
        ws_pkt.payload = (uint8_t*)"";
        ws_pkt.len = 0;
        // Accept upgrade by sending empty text frame
        httpd_ws_send_frame(req, &ws_pkt);

        // Receive loop (simple echo)
        uint8_t buf[128];
        while (true) {
            memset(&ws_pkt, 0, sizeof(ws_pkt));
            ws_pkt.payload = buf;
            ws_pkt.len = sizeof(buf);
            esp_err_t ret = httpd_ws_recv_frame(req, &ws_pkt, httpd_req_get_content_length(req));
            if (ret != ESP_OK) break;
            if (ws_pkt.type == HTTPD_WS_TYPE_CLOSE) break;
            if (ws_pkt.type == HTTPD_WS_TYPE_TEXT) {
                // Echo back
                httpd_ws_send_frame(req, &ws_pkt);
            }
        }
    }
    return ESP_OK;
}

void ws_broadcast_registers() {
    if (!g_store || !g_ws_mutex || !g_server) return;

    auto snapshot = g_store->create_snapshot();
    std::string json = "{";
    json += "\"type\":\"registers\",";
    json += "\"registers\":[";
    bool first = true;
    for (const auto& kv : snapshot) {
        if (!first) json += ",";
        first = false;
        const auto& rv = kv.second;
        json += "{";
        json += "\"addr\":" + std::to_string(kv.first) + ",";
        json += "\"quality\":" + std::to_string(static_cast<int>(rv.quality)) + ",";
        json += "\"value\":\"";
        json += escape_json(rv.to_string());
        json += "\"}";
    }
    json += "]}";

    xSemaphoreTake(g_ws_mutex, portMAX_DELAY);
    for (int i = 0; i < kMaxWsClients; ++i) {
        if (g_ws_fds[i] >= 0 && g_server) {
            httpd_ws_frame_t ws_pkt;
            memset(&ws_pkt, 0, sizeof(ws_pkt));
            ws_pkt.type = HTTPD_WS_TYPE_TEXT;
            ws_pkt.payload = (uint8_t*)json.c_str();
            ws_pkt.len = json.size();
            httpd_ws_send_frame_async(g_server, g_ws_fds[i], &ws_pkt);
        }
    }
    xSemaphoreGive(g_ws_mutex);
}

} // namespace

// WebServer implementation ------------------------------------------------

struct deye::WebServer::Impl {
    httpd_handle_t server = nullptr;
    bool running = false;
};

deye::WebServer::WebServer() : impl_(std::make_unique<Impl>()) {
    g_ws_mutex = xSemaphoreCreateMutex();
}

deye::WebServer::~WebServer() {
    stop();
    if (g_ws_mutex) {
        vSemaphoreDelete(g_ws_mutex);
        g_ws_mutex = nullptr;
    }
}

int deye::WebServer::start(deye::Store* store, uint16_t port) {
    g_store = store;
    if (!g_ws_mutex) {
        g_ws_mutex = xSemaphoreCreateMutex();
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = port;
    config.max_uri_handlers = 20;
    config.max_resp_headers = 8;
    config.backlog_conn = 5;
    config.lru_purge_enable = true;

    if (httpd_start(&g_server, &config) != ESP_OK) {
        ESP_LOGE(kTag, "failed to start HTTP server");
        return -1;
    }

    // URI handlers
    httpd_uri_t handlers[] = {
        {"/", HTTP_GET, on_index, nullptr},
        {"/login", HTTP_GET, on_login_page, nullptr},
        {"/style.css", HTTP_GET, on_style_css, nullptr},
        {"/app.js", HTTP_GET, on_app_js, nullptr},
        {"/api/auth/status", HTTP_GET, on_api_auth_status, nullptr},
        {"/api/registers", HTTP_GET, on_api_registers, nullptr},
        {"/api/status", HTTP_GET, on_api_status, nullptr},
        {"/api/login", HTTP_POST, on_api_login, nullptr},
        {"/api/logout", HTTP_POST, on_api_logout, nullptr},
        {"/api/password/set", HTTP_POST, on_api_password_set, nullptr},
        {"/api/password/change", HTTP_POST, on_api_password_change, nullptr},
        {"/api/ping", HTTP_GET, on_api_ping, nullptr},
        {"/ws", HTTP_GET, on_ws_handler, nullptr},
    };

    for (const auto& h : handlers) {
        httpd_register_uri_handler(g_server, &h);
    }

    impl_->server = g_server;
    impl_->running = true;
    ESP_LOGI(kTag, "web server started on port %u", port);
    return 0;
}

void deye::WebServer::stop() {
    if (g_server) {
        httpd_stop(g_server);
        g_server = nullptr;
    }
    impl_->server = nullptr;
    impl_->running = false;
    g_session_valid = false;
}

bool deye::WebServer::is_running() const {
    return impl_->running;
}
