#pragma once

#include "link_fsm.hpp"
#include "solarman_v5_link.hpp"
#include "retry_policy.hpp"
#include "transport_budget.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace deye {

enum class LinkType {
    SolarmanV5,     // Реализовано: SolarmanV5Link : ILink
    ModbusRTU,      // Зарезервировано: NotImplemented
    BleWible,       // Зарезервировано: NotImplemented (WiBLE BLE)
};

enum class LinkFactoryError {
    None,
    NotImplemented,
    InvalidType,
    AllocationFailed,
};

// Результат создания ссылки — ошибка-значение, не исключение, не nullptr
struct LinkCreationResult {
    LinkFactoryError error = LinkFactoryError::None;
    ILink* link = nullptr;  // Владелец — вызовчик, не используем unique_ptr в ядре
};

class LinkFactory {
public:
    static LinkCreationResult create_link(LinkType type,
                                          RetryPolicy* retry_policy,
                                          TransportBudget* budget,
                                          const std::string& device_id);

    static LinkCreationResult create_link(const std::string& type_name,
                                          RetryPolicy* retry_policy,
                                          TransportBudget* budget,
                                          const std::string& device_id);

    static std::vector<std::string> get_available_link_types();
    static std::string get_link_type_description(LinkType type);
    static bool is_link_type_implemented(LinkType type);

private:
    static LinkCreationResult create_solarman_v5_link(RetryPolicy* retry_policy,
                                                      TransportBudget* budget,
                                                      const std::string& device_id);
    static LinkCreationResult create_not_implemented(LinkType type);
};

} // namespace deye
