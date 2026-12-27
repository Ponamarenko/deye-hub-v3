#pragma once

#include "store.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace deye {

class StoreSnapshot {
public:
    explicit StoreSnapshot(const Store::RegisterMap& snapshot_data, 
                          const std::string& snapshot_id = "");
    
    const Store::RegisterMap& get_data() const;
    const std::string& get_id() const;
    uint64_t get_timestamp_ms() const;
    uint64_t get_age_ms(uint64_t now_ms) const;
    
    bool is_valid() const;
    bool is_expired(uint64_t now_ms, uint32_t max_age_ms) const;
    
    size_t size() const;
    std::vector<uint16_t> get_changed_addresses(const Store::RegisterMap& other) const;
    
    std::string to_string() const;
    
private:
    Store::RegisterMap snapshot_data_;
    std::string snapshot_id_;
    uint64_t timestamp_ms = 0;
    
    std::string generate_snapshot_id();
};

class StoreSnapshotManager {
public:
    explicit StoreSnapshotManager(size_t max_snapshots = 10);
    
    std::shared_ptr<StoreSnapshot> create_snapshot(const Store& store);
    std::shared_ptr<StoreSnapshot> get_latest_snapshot() const;
    std::shared_ptr<StoreSnapshot> get_snapshot_by_id(const std::string& id) const;
    
    std::vector<std::shared_ptr<StoreSnapshot>> get_all_snapshots() const;
    void remove_old_snapshots(uint64_t now_ms, uint32_t max_age_ms);
    void clear_snapshots();
    
    size_t get_max_snapshots() const;
    void set_max_snapshots(size_t max);
    
private:
    std::vector<std::shared_ptr<StoreSnapshot>> snapshots_;
    size_t max_snapshots_;
    
    void remove_oldest_snapshot();
    void add_snapshot(std::shared_ptr<StoreSnapshot> snapshot);
};

} // namespace deye
