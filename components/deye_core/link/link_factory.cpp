#include "link_factory.hpp"
#include <cstring>

namespace deye {

LinkCreationResult LinkFactory::create_link(LinkType type,
                                            RetryPolicy* retry_policy,
                                            TransportBudget* budget,
                                            const std::string& device_id) {
    switch (type) {
        case LinkType::SolarmanV5:
            return create_solarman_v5_link(retry_policy, budget, device_id);
        case LinkType::ModbusRTU:
        case LinkType::BleWible:
            return create_not_implemented(type);
        default:
            return {LinkFactoryError::InvalidType, nullptr};
    }
}

LinkCreationResult LinkFactory::create_link(const std::string& type_name,
                                            RetryPolicy* retry_policy,
                                            TransportBudget* budget,
                                            const std::string& device_id) {
    LinkType type;
    if (type_name == "solarman_v5") {
        type = LinkType::SolarmanV5;
    } else if (type_name == "modbus_rtu") {
        type = LinkType::ModbusRTU;
    } else if (type_name == "ble_wible") {
        type = LinkType::BleWible;
    } else {
        return {LinkFactoryError::InvalidType, nullptr};
    }
    return create_link(type, retry_policy, budget, device_id);
}

std::vector<std::string> LinkFactory::get_available_link_types() {
    return {
        "solarman_v5 - Solarman V5 protocol link (implemented)",
        "modbus_rtu - Modbus RTU protocol link (NotImplemented)",
        "ble_wible - WiBLE BLE link (NotImplemented)",
    };
}

std::string LinkFactory::get_link_type_description(LinkType type) {
    switch (type) {
        case LinkType::SolarmanV5:
            return "Solarman V5 protocol link for Deye Hub communication";
        case LinkType::ModbusRTU:
            return "Modbus RTU protocol link (NotImplemented)";
        case LinkType::BleWible:
            return "WiBLE BLE link (NotImplemented)";
        default:
            return "Unknown link type";
    }
}

bool LinkFactory::is_link_type_implemented(LinkType type) {
    return type == LinkType::SolarmanV5;
}

LinkCreationResult LinkFactory::create_solarman_v5_link(RetryPolicy* retry_policy,
                                                        TransportBudget* budget,
                                                        const std::string& device_id) {
    // Выделение через placement new или статический буфер — без исключений
    auto* link = new (std::nothrow) SolarmanV5Link(retry_policy, budget, device_id);
    if (!link) {
        return {LinkFactoryError::AllocationFailed, nullptr};
    }
    return {LinkFactoryError::None, link};
}

LinkCreationResult LinkFactory::create_not_implemented(LinkType /*type*/) {
    return {LinkFactoryError::NotImplemented, nullptr};
}

} // namespace deye
