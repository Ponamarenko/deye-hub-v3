#pragma once

#include "link_fsm.hpp"
#include "retry_policy.hpp"
#include <memory>
#include <string>
#include <vector>

namespace deye {

enum class LinkType {
    SolarmanV5,
    // Reserved types for future implementation
    ModbusRTU,    // Reserved
    ModbusTCP,    // Reserved  
    Bluetooth,    // Reserved
    HTTP,         // Reserved
    WebSocket     // Reserved
};

class LinkFactory {
public:
    static std::unique_ptr<LinkFsm> create_link(LinkType type);
    static std::unique_ptr<LinkFsm> create_link(const std::string& type_name);
    
    static std::vector<std::string> get_available_link_types();
    static std::string get_link_type_description(LinkType type);
    static bool is_link_type_supported(LinkType type);
    
private:
    static std::unique_ptr<LinkFsm> create_solarman_v5_link();
    static std::unique_ptr<LinkFsm> create_reserved_link(LinkType type);
};

} // namespace deye