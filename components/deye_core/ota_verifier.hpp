#pragma once

#include <cstdint>
#include <string>

namespace deye_core {

// OTA verification result
enum class OtaVerifyResult {
    OK,
    INVALID_SIGNATURE,
    WRONG_TARGET,
    INVALID_FORMAT,
    VERIFICATION_FAILED
};

// OTA image metadata (parsed from signed manifest)
struct OtaImageInfo {
    std::string version;
    std::string target;       // e.g., "deye-hub-v3"
    uint32_t size;            // image size in bytes
    std::string sha256;       // image SHA-256 hex
};

// Verify OTA image signature using Ed25519 public key
// Returns OK if signature is valid and image matches expected target
OtaVerifyResult verify_ota_image(const uint8_t* image_data, size_t image_size,
                                 const uint8_t* signature, size_t signature_size,
                                 const OtaImageInfo& expected_info,
                                 std::string& error_msg);

// Parse OTA manifest JSON and extract image info
bool parse_ota_manifest(const std::string& manifest_json, OtaImageInfo& info, std::string& error_msg);

// Compute SHA-256 of image data
std::string compute_sha256(const uint8_t* data, size_t size);

} // namespace deye_core