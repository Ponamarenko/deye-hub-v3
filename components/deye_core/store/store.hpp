#pragma once

#include "register_value.hpp"
#include <unordered_map>
#include <memory>
#include <vector>
#include <string>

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
    
    const RegisterValue* get_register_value(uint16_t address) const;
    bool has_register_value(uint16_t address) const;
    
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
    
    // Age operations
    void remove_old_values(std::chrono::seconds max_age);
    std::chrono::seconds get_oldest_value_age() const;
    
    // Statistics
    size_t get_count_by_quality(Quality quality) const;
    double get_quality_percentage() const;
    
    // Debug
    std::string to_string() const;
    
private:
    RegisterMap register_values_;
    MetadataMap metadata_;
    
    RegisterValue* get_register_value_internal(uint16_t address);
};

} // namespace deye