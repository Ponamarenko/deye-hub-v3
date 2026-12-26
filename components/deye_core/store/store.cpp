#include "store.hpp"
#include <algorithm>
#include <chrono>
#include <sstream>

namespace deye {

Store::Store() : register_values_(), metadata_() {
}

void Store::set_register_value(uint16_t address, std::variant<float, uint32_t, bool> value, 
                              Quality quality, const std::string& description) {
    RegisterValue* existing = get_register_value_internal(address);
    
    if (existing) {
        existing->value = value;
        existing->quality = quality;
        existing->description = description;
        existing->timestamp = std::chrono::steady_clock::now();
    } else {
        register_values_[address] = RegisterValue(address, value, quality, description);
    }
}

void Store::set_register_value(uint16_t address, std::variant<float, uint32_t, bool> value, 
                              Quality quality) {
    set_register_value(address, value, quality, "");
}

const RegisterValue* Store::get_register_value(uint16_t address) const {
    auto it = register_values_.find(address);
    return it != register_values_.end() ? &it->second : nullptr;
}

bool Store::has_register_value(uint16_t address) const {
    return register_values_.find(address) != register_values_.end();
}

void Store::add_metadata(const RegisterMetadata& metadata) {
    metadata_[metadata.address] = metadata;
}

const RegisterMetadata* Store::get_metadata(uint16_t address) const {
    auto it = metadata_.find(address);
    return it != metadata_.end() ? &it->second : nullptr;
}

void Store::clear() {
    register_values_.clear();
    metadata_.clear();
}

size_t Store::size() const {
    return register_values_.size();
}

Store::RegisterMap Store::create_snapshot() const {
    return register_values_;
}

void Store::restore_snapshot(const RegisterMap& snapshot) {
    register_values_ = snapshot;
}

std::vector<uint16_t> Store::get_all_addresses() const {
    std::vector<uint16_t> addresses;
    for (const auto& pair : register_values_) {
        addresses.push_back(pair.first);
    }
    return addresses;
}

std::vector<uint16_t> Store::get_addresses_by_quality(Quality quality) const {
    std::vector<uint16_t> addresses;
    for (const auto& pair : register_values_) {
        if (pair.second.quality == quality) {
            addresses.push_back(pair.first);
        }
    }
    return addresses;
}

void Store::remove_old_values(std::chrono::seconds max_age) {
    auto now = std::chrono::steady_clock::now();
    auto it = register_values_.begin();
    
    while (it != register_values_.end()) {
        auto age = std::chrono::duration_cast<std::chrono::seconds>(now - it->second.timestamp);
        if (age > max_age) {
            it = register_values_.erase(it);
        } else {
            ++it;
        }
    }
}

std::chrono::seconds Store::get_oldest_value_age() const {
    if (register_values_.empty()) {
        return std::chrono::seconds(0);
    }
    
    auto now = std::chrono::steady_clock::now();
    std::chrono::seconds oldest = std::chrono::seconds(0);
    
    for (const auto& pair : register_values_) {
        auto age = std::chrono::duration_cast<std::chrono::seconds>(now - pair.second.timestamp);
        if (age > oldest) {
            oldest = age;
        }
    }
    
    return oldest;
}

size_t Store::get_count_by_quality(Quality quality) const {
    size_t count = 0;
    for (const auto& pair : register_values_) {
        if (pair.second.quality == quality) {
            count++;
        }
    }
    return count;
}

double Store::get_quality_percentage() const {
    if (register_values_.empty()) {
        return 0.0;
    }
    
    size_t good_count = get_count_by_quality(Quality::Good) + 
                       get_count_by_quality(Quality::Uncertain);
    return (static_cast<double>(good_count) / register_values_.size()) * 100.0;
}

std::string Store::to_string() const {
    std::stringstream ss;
    ss << "Store with " << size() << " registers:\n";
    
    for (const auto& pair : register_values_) {
        const auto& value = pair.second;
        ss << "  0x" << std::hex << value.address << std::dec << ": ";
        
        std::visit([&ss](const auto& v) {
            ss << v;
        }, value.value);
        
        ss << " (Quality: " << static_cast<int>(value.quality) << ")";
        if (!value.description.empty()) {
            ss << " - " << value.description;
        }
        ss << "\n";
    }
    
    return ss.str();
}

RegisterValue* Store::get_register_value_internal(uint16_t address) {
    auto it = register_values_.find(address);
    return it != register_values_.end() ? &it->second : nullptr;
}

} // namespace deye