#pragma once

#include "register_value.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>
#include <string>
#include <unordered_map>

namespace deye {

class Store {
public:
    using RegisterMap = std::unordered_map<uint16_t, RegisterValue>;
    using MetadataMap = std::unordered_map<uint16_t, RegisterMetadata>;
    
    explicit Store();
    
    // Register operations
    void set_register_value(uint16_t address, std::variant<float, uint32_t, bool> value, 
                           Quality quality = Quality::Good);
    void set_register_value(uint16_t address, std::variant<float, uint32_t, bool> value, 
                           Quality quality, const std::string& description);

    // Add a value to the history and update the current value (adapted from v1.7.x Store::add).
    // Keeps at most kMaxHistoryEntries entries per address; older entries are dropped.
    void add_register_value(uint16_t address, std::variant<float, uint32_t, bool> value,
                            Quality quality = Quality::Good,
                            const std::string& description = "");

    const RegisterValue* get_register_value(uint16_t address) const;
    bool has_register_value(uint16_t address) const;

    // History (adapted from v1.7.x Store::get_all / Store::get_latest).
    // Returns history newest-first. max_entries=0 means all stored entries.
    std::vector<RegisterValue> get_history(uint16_t address,
                                           size_t max_entries = 0) const;
    size_t get_history_size(uint16_t address) const;
    void clear_history(uint16_t address);

    static constexpr size_t kMaxHistoryEntries = 10;

    // Metadata operations
    void add_metadata(const RegisterMetadata& metadata);
    const RegisterMetadata* get_metadata(uint16_t address) const;
    
    // Store operations
    void clear();
    size_t size() const;
    
    // Snapshot operations
    RegisterMap create_snapshot() const;
    void restore_snapshot(const RegisterMap& snapshot);
    
    // Query operations
    std::vector<uint16_t> get_all_addresses() const;
    std::vector<uint16_t> get_addresses_by_quality(Quality quality) const;
    
    // Statistics
    size_t get_count_by_quality(Quality quality) const;
    double get_quality_percentage() const;
    
    // Debug
    std::string to_string() const;
    
private:
    RegisterMap register_values_;
    MetadataMap metadata_;
    using HistoryMap = std::unordered_map<uint16_t, std::vector<RegisterValue>>;
    HistoryMap history_;
    
    RegisterValue* get_register_value_internal(uint16_t address);
};

} // namespace deye
