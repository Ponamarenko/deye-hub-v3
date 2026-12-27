#pragma once

#include "link_fsm.hpp"
#include "retry_policy.hpp"
#include "transport_budget.hpp"
#include "../store/register_value.hpp"
#include "../scheduler/request.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>

namespace deye {

class IByteStream {
public:
    virtual ~IByteStream() = default;
    virtual bool write(const uint8_t* data, size_t len) = 0;
};

// ILink — чистый интерфейс связи. Реализации не используют исключения в горячем пути.
class ILink {
public:
    virtual ~ILink() = default;

    // Состояние
    virtual LinkState get_state() const = 0;
    virtual bool is_connected() const = 0;
    virtual bool is_connecting() const = 0;
    virtual bool is_disconnected() const = 0;
    virtual bool is_error() const = 0;

    // События
    virtual void connect() = 0;
    virtual void disconnect() = 0;
    virtual void tick(uint64_t now_ms) = 0;

    // Отправка кадра (звёздочка = горячий путь, без исключений)
    virtual bool send_frame(const uint8_t* data, size_t len) = 0;

    // Приём кадра (вызывается из HAL при получении данных)
    virtual void on_frame_received(const uint8_t* data, size_t len) = 0;

    // Результат последней операции
    virtual const RequestResult& last_result() const = 0;
    virtual bool last_operation_ok() const = 0;

    // Бюджет трафика
    virtual bool can_send(uint32_t bytes) const = 0;

    // Поток байтов (может отсутствовать в host-тестах)
    virtual void set_stream(IByteStream* stream) = 0;

    // Идентификатор логгера
    virtual const std::string& device_id() const = 0;
};

// SolarmanV5Link — конкретная реализация ILink для протокола Solarman V5.
// Собирается из: IStream (интерфейс байтового потока), LinkFsm (автомат),
// RetryPolicy, TransportBudget, построитель и парсер V5 кадров.
class SolarmanV5Link : public ILink {
public:
    SolarmanV5Link(RetryPolicy* retry_policy, TransportBudget* budget,
                   const std::string& device_id, uint32_t logger_sn = 0);
    ~SolarmanV5Link() override = default;

    // ILink
    LinkState get_state() const override;
    bool is_connected() const override;
    bool is_connecting() const override;
    bool is_disconnected() const override;
    bool is_error() const override;

    void connect() override;
    void disconnect() override;
    void tick(uint64_t now_ms) override;

    bool send_frame(const uint8_t* data, size_t len) override;
    void on_frame_received(const uint8_t* data, size_t len) override;

    const RequestResult& last_result() const override;
    bool last_operation_ok() const override;

    bool can_send(uint32_t bytes) const override;
    void set_stream(IByteStream* stream) override;
    const std::string& device_id() const override;

private:
    LinkFsm fsm_;
    RetryPolicy* retry_policy_;
    TransportBudget* budget_;
    std::string device_id_;
    RequestResult last_result_;
    uint32_t sequence_id_ = 0;
    uint32_t logger_sn_ = 0;
    IByteStream* stream_ = nullptr;

    bool build_v5_request(const uint8_t* data, size_t len, std::vector<uint8_t>& out);
    bool parse_v5_response(const uint8_t* data, size_t len, RequestResult& out);
};

} // namespace deye
