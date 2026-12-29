#include "config.hpp"

namespace deye_config {

bool InMemoryConfigStore::get(const std::string& key, std::string& value) const {
    auto it = store_.find(key);
    if (it == store_.end()) {
        return false;
    }
    value = it->second;
    return true;
}

bool InMemoryConfigStore::set(const std::string& key, const std::string& value) {
    if (key.empty()) {
        return false;
    }
    store_[key] = value;
    return true;
}

bool InMemoryConfigStore::remove(const std::string& key) {
    return store_.erase(key) > 0;
}

std::vector<std::string> InMemoryConfigStore::keys() const {
    std::vector<std::string> result;
    result.reserve(store_.size());
    for (const auto& entry : store_) {
        result.push_back(entry.first);
    }
    return result;
}

bool InMemoryConfigStore::contains(const std::string& key) const {
    return store_.find(key) != store_.end();
}

void InMemoryConfigStore::clear() {
    store_.clear();
}

} // namespace deye_config
