#include "store_snapshot.hpp"
#include <algorithm>
#include <chrono>
#include <sstream>

namespace deye {

StoreSnapshot::StoreSnapshot(const Store::RegisterMap& snapshot_data, 
                            const std::string& snapshot_id)
    : snapshot_data_(snapshot_data)
    , snapshot_id_(snapshot_id.empty() ? generate_snapshot_id() : snapshot_id)
    , timestamp_(std::chrono::steady_clock::now()) {
}

const Store::RegisterMap& StoreSnapshot::get_data() const {
    return snapshot_data_;
}

const std::string& StoreSnapshot::get_id() const {
    return snapshot_id_;
}

std::chrono::steady_clock::time_point StoreSnapshot::get_timestamp() const {
    return timestamp_;
}

std::chrono::seconds StoreSnapshot::get_age() const {
    auto now = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(now - timestamp_);
}

bool StoreSnapshot::is_valid() const {
    return !snapshot_data_.empty();
}

bool StoreSnapshot::is_expired(std::chrono::seconds max_age) const {
    return get_age() > max_age;
}

size_t StoreSnapshot::size() const {
    return snapshot_data_.size();
}

std::vector<uint16_t> StoreSnapshot::get_changed_addresses(const Store::RegisterMap& other) const {
    std::vector<uint16_t> changed;
    
    for (const auto& pair : snapshot_data_) {
        auto it = other.find(pair.first);
        if (it == other.end() || it->second.value != pair.second.value) {
            changed.push_back(pair.first);
        }
    }
    
    return changed;
}

std::string StoreSnapshot::to_string() const {
    std::stringstream ss;
    ss << "Snapshot ID: " << snapshot_id_ << "\n";
    ss << "Timestamp: " << std::chrono::duration_cast<std::chrono::seconds>(
        timestamp_.time_since_epoch()).count() << "\n";
    ss << "Size: " << size() << " registers\n";
    ss << "Age: " << get_age().count() << " seconds\n";
    return ss.str();
}

std::string StoreSnapshot::generate_snapshot_id() {
    auto now = std::chrono::steady_clock::now();
    auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    return "snapshot_" + std::to_string(timestamp);
}

StoreSnapshotManager::StoreSnapshotManager(size_t max_snapshots) 
    : max_snapshots_(max_snapshots) {
}

std::shared_ptr<StoreSnapshot> StoreSnapshotManager::create_snapshot(const Store& store) {
    auto snapshot = std::make_shared<StoreSnapshot>(store.create_snapshot());
    add_snapshot(snapshot);
    return snapshot;
}

std::shared_ptr<StoreSnapshot> StoreSnapshotManager::get_latest_snapshot() const {
    if (snapshots_.empty()) {
        return nullptr;
    }
    return snapshots_.back();
}

std::shared_ptr<StoreSnapshot> StoreSnapshotManager::get_snapshot_by_id(const std::string& id) const {
    for (const auto& snapshot : snapshots_) {
        if (snapshot->get_id() == id) {
            return snapshot;
        }
    }
    return nullptr;
}

std::vector<std::shared_ptr<StoreSnapshot>> StoreSnapshotManager::get_all_snapshots() const {
    return snapshots_;
}

void StoreSnapshotManager::remove_old_snapshots(std::chrono::seconds max_age) {
    auto it = snapshots_.begin();
    while (it != snapshots_.end()) {
        if ((*it)->is_expired(max_age)) {
            it = snapshots_.erase(it);
        } else {
            ++it;
        }
    }
}

void StoreSnapshotManager::clear_snapshots() {
    snapshots_.clear();
}

size_t StoreSnapshotManager::get_max_snapshots() const {
    return max_snapshots_;
}

void StoreSnapshotManager::set_max_snapshots(size_t max) {
    max_snapshots_ = max;
    
    // Remove excess snapshots if needed
    while (snapshots_.size() > max_snapshots_) {
        remove_oldest_snapshot();
    }
}

void StoreSnapshotManager::remove_oldest_snapshot() {
    if (!snapshots_.empty()) {
        snapshots_.erase(snapshots_.begin());
    }
}

void StoreSnapshotManager::add_snapshot(std::shared_ptr<StoreSnapshot> snapshot) {
    snapshots_.push_back(snapshot);
    
    // Remove excess snapshots if needed
    while (snapshots_.size() > max_snapshots_) {
        remove_oldest_snapshot();
    }
}

} // namespace deye