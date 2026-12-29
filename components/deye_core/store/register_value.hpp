#pragma once

#include <cstdint>
#include <variant>
#include <string>

namespace deye {

enum class Quality {
    Good = 0,
    Uncertain = 1,
    Bad = 2,
    NotAvailable = 3
};

struct RegisterValue {
    uint16_t address;
    std::variant<float, uint32_t, bool> value;
    Quality quality;
    uint64_t timestamp_ms = 0;
    std::string description;

    RegisterValue() : address(0), quality(Quality::NotAvailable) {}

    RegisterValue(uint16_t addr, std::variant<float, uint32_t, bool> val,
                  Quality qual = Quality::Good, const std::string& desc = "")
        : address(addr), value(val), quality(qual), timestamp_ms(0),
          description(desc) {}

    template<typename T>
    T get_value() const {
        return std::get<T>(value);
    }

    bool is_valid() const {
        return quality != Quality::NotAvailable;
    }

    uint64_t get_age_ms(uint64_t now_ms) const {
        return (now_ms >= timestamp_ms) ? (now_ms - timestamp_ms) : 0;
    }

    // Human-readable rendering of the stored value (no dynamic allocation in hot path;
    // used for debug/UI JSON output).
    std::string to_string() const;
};

struct RegisterMetadata {
    uint16_t address;
    std::string name;
    std::string unit;
    float scale;
    std::string description;
    bool is_readonly;

    RegisterMetadata() : address(0), scale(1.0f), is_readonly(true) {}

    RegisterMetadata(uint16_t addr, const std::string& n, const std::string& u,
                    float s, const std::string& desc, bool readonly = true)
        : address(addr), name(n), unit(u), scale(s), description(desc), is_readonly(readonly) {}
};

} // namespace deye
