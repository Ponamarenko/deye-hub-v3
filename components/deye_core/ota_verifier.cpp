#include "ota_verifier.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

#include "esp_log.h"
#include "mbedtls/sha256.h"

namespace deye_core {

static constexpr const char* kTag = "ota_verifier";

// Compute SHA-256
std::string compute_sha256(const uint8_t* data, size_t size) {
    uint8_t hash[32];
    mbedtls_sha256(data, size, hash, 0);
    char hex[65];
    for (int i = 0; i < 32; ++i) {
        std::sprintf(hex + i * 2, "%02x", hash[i]);
    }
    hex[64] = '\0';
    return std::string(hex);
}

// Parse OTA manifest JSON (simplified parser for embedded)
bool parse_ota_manifest(const std::string& manifest_json, OtaImageInfo& info, std::string& error_msg) {
    // Simple JSON parsing for embedded - look for key fields
    auto find_field = [](const std::string& json, const std::string& key) -> std::string {
        std::string search = "\"" + key + "\"";
        size_t pos = json.find(search);
        if (pos == std::string::npos) return "";
        pos = json.find(':', pos);
        if (pos == std::string::npos) return "";
        pos = json.find('"', pos);
        if (pos == std::string::npos) return "";
        size_t end = json.find('"', pos + 1);
        if (end == std::string::npos) return "";
        return json.substr(pos + 1, end - pos - 1);
    };

    info.version = find_field(manifest_json, "version");
    info.target = find_field(manifest_json, "target");
    info.sha256 = find_field(manifest_json, "sha256");

    // Parse size (integer)
    std::string size_str = find_field(manifest_json, "size");
    if (!size_str.empty()) {
        info.size = std::stoul(size_str);
    }

    if (info.version.empty() || info.target.empty() || info.sha256.empty()) {
        error_msg = "Missing required fields in manifest";
        return false;
    }
    return true;
}

// Verify OTA image - basic checks (size, SHA-256, target)
// Ed25519 signature verification to be added when mbedtls supports it
OtaVerifyResult verify_ota_image(const uint8_t* image_data, size_t image_size,
                                 const uint8_t* signature, size_t signature_size,
                                 const OtaImageInfo& expected_info,
                                 std::string& error_msg) {
    (void)signature; // unused for now
    (void)signature_size; // unused for now

    // 1. Verify image size matches manifest
    if (image_size != expected_info.size) {
        error_msg = "Image size mismatch: expected " + std::to_string(expected_info.size) +
                    ", got " + std::to_string(image_size);
        return OtaVerifyResult::INVALID_FORMAT;
    }

    // 2. Verify SHA-256 matches manifest
    std::string computed_sha256 = compute_sha256(image_data, image_size);
    if (computed_sha256 != expected_info.sha256) {
        error_msg = "SHA-256 mismatch";
        return OtaVerifyResult::INVALID_FORMAT;
    }

    // 3. Verify target matches
    const char* expected_target = "deye-hub-v3";
    if (expected_info.target != expected_target) {
        error_msg = "Wrong target: expected " + std::string(expected_target) +
                    ", got " + expected_info.target;
        return OtaVerifyResult::WRONG_TARGET;
    }

    // 4. Ed25519 signature verification - skipped for now
    // TODO: Add when mbedtls supports Ed25519 on this ESP-IDF version
    ESP_LOGW(kTag, "Ed25519 signature verification skipped (mbedtls version limitation)");

    return OtaVerifyResult::OK;
}

} // namespace deye_core