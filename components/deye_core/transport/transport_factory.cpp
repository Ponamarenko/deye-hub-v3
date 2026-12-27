#include "transport_factory.hpp"
#include <vector>
#include <string>

namespace deye {

TransportPtr TransportFactory::create_transport(TransportType type, const TransportConfig& config) {
    switch (type) {
        case TransportType::SolarmanV5:
            return create_solarman_v5_transport(config);
        case TransportType::ModbusRTU:
            return create_modbus_rtu_transport(config);
        default:
            return nullptr;
    }
}

std::vector<std::string> TransportFactory::get_available_transports() {
    return {
        "SolarmanV5 - Solarman V5 protocol transport",
        "ModbusRTU - Modbus RTU protocol transport"
    };
}

std::string TransportFactory::get_transport_description(TransportType type) {
    switch (type) {
        case TransportType::SolarmanV5:
            return "Solarman V5 protocol transport for TCP communication";
        case TransportType::ModbusRTU:
            return "Modbus RTU protocol transport for serial communication";
        default:
            return "Unknown transport type";
    }
}

TransportPtr TransportFactory::create_solarman_v5_transport(const TransportConfig& /*config*/) {
    // Placeholder implementation - not implemented yet
    return nullptr;
}

TransportPtr TransportFactory::create_modbus_rtu_transport(const TransportConfig& /*config*/) {
    // Placeholder implementation - not implemented yet
    return nullptr;
}

} // namespace deye
