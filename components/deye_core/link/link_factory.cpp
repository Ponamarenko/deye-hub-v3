#include "link_factory.hpp"
#include <stdexcept>
#include <map>
#include <memory>

namespace deye {

std::unique_ptr<LinkFsm> LinkFactory::create_link(LinkType type) {
    switch (type) {
        case LinkType::SolarmanV5:
            return create_solarman_v5_link();
        default:
            return create_reserved_link(type);
    }
}

std::unique_ptr<LinkFsm> LinkFactory::create_link(const std::string& type_name) {
    static const std::map<std::string, LinkType> type_map = {
        {"solarman_v5", LinkType::SolarmanV5},
        {"modbus_rtu", LinkType::ModbusRTU},
        {"modbus_tcp", LinkType::ModbusTCP},
        {"bluetooth", LinkType::Bluetooth},
        {"http", LinkType::HTTP},
        {"websocket", LinkType::WebSocket}
    };
    
    auto it = type_map.find(type_name);
    if (it != type_map.end()) {
        return create_link(it->second);
    }
    
    throw std::invalid_argument("Unknown link type: " + type_name);
}

std::vector<std::string> LinkFactory::get_available_link_types() {
    return {
        "solarman_v5 - Solarman V5 protocol link",
        "modbus_rtu - Modbus RTU protocol link (reserved)",
        "modbus_tcp - Modbus TCP protocol link (reserved)",
        "bluetooth - Bluetooth link (reserved)",
        "http - HTTP link (reserved)",
        "websocket - WebSocket link (reserved)"
    };
}

std::string LinkFactory::get_link_type_description(LinkType type) {
    switch (type) {
        case LinkType::SolarmanV5:
            return "Solarman V5 protocol link for Dye Hub communication";
        case LinkType::ModbusRTU:
            return "Modbus RTU protocol link (reserved for future implementation)";
        case LinkType::ModbusTCP:
            return "Modbus TCP protocol link (reserved for future implementation)";
        case LinkType::Bluetooth:
            return "Bluetooth link (reserved for future implementation)";
        case LinkType::HTTP:
            return "HTTP link (reserved for future implementation)";
        case LinkType::WebSocket:
            return "WebSocket link (reserved for future implementation)";
        default:
            return "Unknown link type";
    }
}

bool LinkFactory::is_link_type_supported(LinkType type) {
    return type == LinkType::SolarmanV5;
}

std::unique_ptr<LinkFsm> LinkFactory::create_solarman_v5_link() {
    // Create Solarman V5 link with default retry policy
    auto retry_policy = std::make_shared<RetryPolicy>();
    return std::make_unique<LinkFsm>(retry_policy);
}

std::unique_ptr<LinkFsm> LinkFactory::create_reserved_link(LinkType type) {
    // For reserved types, throw an explicit error
    std::string error_msg = "Link type '";
    
    switch (type) {
        case LinkType::ModbusRTU:
            error_msg += "ModbusRTU";
            break;
        case LinkType::ModbusTCP:
            error_msg += "ModbusTCP";
            break;
        case LinkType::Bluetooth:
            error_msg += "Bluetooth";
            break;
        case LinkType::HTTP:
            error_msg += "HTTP";
            break;
        case LinkType::WebSocket:
            error_msg += "WebSocket";
            break;
        default:
            error_msg += "Unknown";
            break;
    }
    
    error_msg += "' is reserved for future implementation and not currently supported.";
    
    throw std::invalid_argument(error_msg);
}

} // namespace deye