#pragma once

#include "transport.hpp"
#include <memory>

namespace deye {

class TransportFactory {
public:
    static TransportPtr create_transport(TransportType type, 
                                        const TransportConfig& config);
    
    static std::vector<std::string> get_available_transports();
    static std::string get_transport_description(TransportType type);
    
private:
    static TransportPtr create_solarman_v5_transport(const TransportConfig& config);
    static TransportPtr create_modbus_rtu_transport(const TransportConfig& config);
};

} // namespace deye