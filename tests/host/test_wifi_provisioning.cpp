#include <gtest/gtest.h>
#include "wifi_provisioning.hpp"

using namespace deye_core;

TEST(WifiProvisioning, CleanBoardStartsApImmediately) {
    // Чистая плата, настроек нет → точка доступа сразу.
    WifiProvisioning p;
    p.init(false, 0);
    EXPECT_EQ(p.state(), WifiProvisioningState::NO_CREDENTIALS_AP);
    EXPECT_TRUE(p.ap_should_be_active());
    EXPECT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    EXPECT_EQ(p.tick(5000), WifiProvisioningCommand::NONE);
}

TEST(WifiProvisioning, StoredCredentialsTryStaUpTo60s) {
    // Настройки есть, при загрузке: подключение до 60 с (APSTA).
    WifiProvisioning p;
    p.init(true, 0);
    EXPECT_EQ(p.state(), WifiProvisioningState::STA_CONNECTING);
    EXPECT_TRUE(p.ap_should_be_active());
    EXPECT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    EXPECT_EQ(p.tick(100), WifiProvisioningCommand::CONNECT_STA);
    EXPECT_EQ(p.tick(59000), WifiProvisioningCommand::NONE);
}

TEST(WifiProvisioning, TimeoutAt59sNoEmergencyYetAt61sEmergencyAp) {
    // Границы 59/61 с.
    WifiProvisioning p;
    p.init(true, 0);
    ASSERT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    ASSERT_EQ(p.tick(100), WifiProvisioningCommand::CONNECT_STA);
    EXPECT_EQ(p.tick(59100), WifiProvisioningCommand::NONE);
    EXPECT_EQ(p.state(), WifiProvisioningState::STA_CONNECTING);
    EXPECT_EQ(p.tick(61100), WifiProvisioningCommand::CONNECT_STA);
    EXPECT_EQ(p.state(), WifiProvisioningState::EMERGENCY_AP);
    EXPECT_TRUE(p.ap_should_be_active());
}

TEST(WifiProvisioning, EmergencyApRetriesEvery30s) {
    // Аварийная точка доступа: фоновые попытки раз в 30 с (AP+STA).
    WifiProvisioning p;
    p.init(true, 0);
    ASSERT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    ASSERT_EQ(p.tick(100), WifiProvisioningCommand::CONNECT_STA);
    ASSERT_EQ(p.tick(61100), WifiProvisioningCommand::CONNECT_STA);

    EXPECT_EQ(p.tick(61100 + 29000), WifiProvisioningCommand::NONE);
    EXPECT_EQ(p.tick(61100 + 31000), WifiProvisioningCommand::CONNECT_STA);
    EXPECT_EQ(p.state(), WifiProvisioningState::EMERGENCY_AP);
    EXPECT_TRUE(p.ap_should_be_active());
}

TEST(WifiProvisioning, ConnectedDuringApGraceTurnsOffApAfter60s) {
    // Подключилась при working AP → AP гаснет через 60 с.
    WifiProvisioning p;
    p.init(false, 0);
    ASSERT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    p.OnStaConnected(10000);
    EXPECT_EQ(p.state(), WifiProvisioningState::AP_GRACE_AFTER_ONLINE);
    EXPECT_TRUE(p.ap_should_be_active());
    EXPECT_EQ(p.tick(10000 + 59000), WifiProvisioningCommand::NONE);
    EXPECT_EQ(p.state(), WifiProvisioningState::AP_GRACE_AFTER_ONLINE);
    EXPECT_EQ(p.tick(10000 + 61000), WifiProvisioningCommand::STOP_AP);
    EXPECT_EQ(p.state(), WifiProvisioningState::ONLINE);
    EXPECT_FALSE(p.ap_should_be_active());
}

TEST(WifiProvisioning, StoredCredentialsSuccessTurnsOffApAfter60s) {
    // Настройки есть при загрузке: успех → AP гаснет через 60 с (п.6).
    WifiProvisioning p;
    p.init(true, 0);
    ASSERT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    ASSERT_EQ(p.tick(100), WifiProvisioningCommand::CONNECT_STA);
    p.OnStaConnected(5000);
    EXPECT_EQ(p.state(), WifiProvisioningState::AP_GRACE_AFTER_ONLINE);
    EXPECT_TRUE(p.ap_should_be_active());
    EXPECT_EQ(p.tick(5000 + 61000), WifiProvisioningCommand::STOP_AP);
    EXPECT_EQ(p.state(), WifiProvisioningState::ONLINE);
    EXPECT_FALSE(p.ap_should_be_active());
    EXPECT_EQ(p.tick(70000), WifiProvisioningCommand::NONE);
}

TEST(WifiProvisioning, LostConnectionRetries60sThenEmergencyAp) {
    // Плата работала и потеряла сеть: переподключение 60 с, затем аварийная AP.
    WifiProvisioning p;
    p.init(true, 0);
    ASSERT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    ASSERT_EQ(p.tick(100), WifiProvisioningCommand::CONNECT_STA);
    p.OnStaConnected(5000);
    ASSERT_EQ(p.tick(5000 + 61000), WifiProvisioningCommand::STOP_AP);
    ASSERT_EQ(p.state(), WifiProvisioningState::ONLINE);

    p.OnStaDisconnected(100000);
    EXPECT_EQ(p.state(), WifiProvisioningState::STA_CONNECTING);
    EXPECT_EQ(p.tick(100000), WifiProvisioningCommand::DISCONNECT_STA);
    EXPECT_EQ(p.tick(100001), WifiProvisioningCommand::CONNECT_STA);
    EXPECT_EQ(p.tick(100000 + 59000), WifiProvisioningCommand::NONE);
    // AP была погашена после онлайна → через 60 с поднимается снова.
    EXPECT_EQ(p.tick(100000 + 61000), WifiProvisioningCommand::START_AP);
    EXPECT_EQ(p.tick(100000 + 61100), WifiProvisioningCommand::CONNECT_STA);
    EXPECT_EQ(p.state(), WifiProvisioningState::EMERGENCY_AP);
    EXPECT_TRUE(p.ap_should_be_active());
}

TEST(WifiProvisioning, NewCredentialsProbe60sKeepsApOnFailure) {
    // Новые данные Wi-Fi сохранены: проба 60 с; не вышло — AP остаётся.
    WifiProvisioning p;
    p.init(false, 0);
    ASSERT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    p.OnCredentialsSaved(20000);
    EXPECT_EQ(p.state(), WifiProvisioningState::STA_CONNECTING);
    EXPECT_TRUE(p.ap_should_be_active());
    EXPECT_EQ(p.tick(20000), WifiProvisioningCommand::DISCONNECT_STA);
    EXPECT_EQ(p.tick(20001), WifiProvisioningCommand::CONNECT_STA);
    EXPECT_EQ(p.tick(20000 + 61000), WifiProvisioningCommand::CONNECT_STA);
    EXPECT_EQ(p.state(), WifiProvisioningState::EMERGENCY_AP);
    EXPECT_TRUE(p.ap_should_be_active());
}

TEST(WifiProvisioning, NewCredentialsSuccessTurnsOffApAfter60s) {
    WifiProvisioning p;
    p.init(false, 0);
    ASSERT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    p.OnCredentialsSaved(1000);
    ASSERT_EQ(p.tick(1000), WifiProvisioningCommand::DISCONNECT_STA);
    ASSERT_EQ(p.tick(1001), WifiProvisioningCommand::CONNECT_STA);
    p.OnStaConnected(3000);
    EXPECT_EQ(p.state(), WifiProvisioningState::AP_GRACE_AFTER_ONLINE);
    EXPECT_EQ(p.tick(3000 + 61000), WifiProvisioningCommand::STOP_AP);
    EXPECT_EQ(p.state(), WifiProvisioningState::ONLINE);
}

TEST(WifiProvisioning, BootResetRestoresCleanAp) {
    WifiProvisioning p;
    p.init(true, 0);
    ASSERT_EQ(p.tick(0), WifiProvisioningCommand::START_AP);
    ASSERT_EQ(p.tick(100), WifiProvisioningCommand::CONNECT_STA);
    p.OnStaConnected(1000);
    ASSERT_EQ(p.tick(1000 + 61000), WifiProvisioningCommand::STOP_AP);
    ASSERT_EQ(p.state(), WifiProvisioningState::ONLINE);

    p.OnNoCredentials(2000);
    EXPECT_EQ(p.state(), WifiProvisioningState::NO_CREDENTIALS_AP);
    EXPECT_EQ(p.tick(2000), WifiProvisioningCommand::START_AP);
    EXPECT_TRUE(p.ap_should_be_active());
}

TEST(WifiProvisioning, StateNames) {
    EXPECT_STREQ(wifi_provisioning_state_name(WifiProvisioningState::NO_CREDENTIALS_AP),
                 "NO_CREDENTIALS_AP");
    EXPECT_STREQ(wifi_provisioning_state_name(WifiProvisioningState::STA_CONNECTING),
                 "STA_CONNECTING");
    EXPECT_STREQ(wifi_provisioning_state_name(WifiProvisioningState::ONLINE), "ONLINE");
    EXPECT_STREQ(wifi_provisioning_state_name(WifiProvisioningState::EMERGENCY_AP),
                 "EMERGENCY_AP");
    EXPECT_STREQ(wifi_provisioning_state_name(WifiProvisioningState::AP_GRACE_AFTER_ONLINE),
                 "AP_GRACE_AFTER_ONLINE");
}

// Тест интеграции: имитация главного цикла main.cpp, который передаёт миллисекунды.
// Ранее баг: main.cpp передавал секунды (now_sec), а автомат ждал миллисекунды.
TEST(WifiProvisioning, MainLoopIntegrationMsNotSec) {
    WifiProvisioning p;
    p.init(true, 0);  // есть сохранённые credentials

    // Имитация main loop: tick каждые 250 мс, передаём накопленные миллисекунды
    uint32_t now_ms = 0;
    for (int i = 0; i < 40; ++i) {  // 40 * 250 мс = 10 с
        now_ms += 250;
        p.tick(now_ms);
    }
    // Через 10 с всё ещё в STA_CONNECTING (таймаут 60 с = 60000 мс)
    EXPECT_EQ(p.state(), WifiProvisioningState::STA_CONNECTING);

    // Продолжаем до 59 с
    for (int i = 0; i < 196; ++i) {  // 196 * 250 мс = 49 с, итого 59 с
        now_ms += 250;
        p.tick(now_ms);
    }
    EXPECT_EQ(p.state(), WifiProvisioningState::STA_CONNECTING);

    // Ещё 2 с (итого 61 с) → EMERGENCY_AP
    now_ms += 2000;
    p.tick(now_ms);
    EXPECT_EQ(p.state(), WifiProvisioningState::EMERGENCY_AP);

    // Проверка фоновых попыток: каждые 30 с = 30000 мс
    now_ms += 29000;  // 29 с
    EXPECT_EQ(p.tick(now_ms), WifiProvisioningCommand::NONE);
    now_ms += 2000;   // 31 с с последней попытки
    EXPECT_EQ(p.tick(now_ms), WifiProvisioningCommand::CONNECT_STA);
}

// Тест: если ошибочно передавать секунды вместо миллисекунд, таймауты сломаны.
// Этот тест документально закрепляет правильное поведение.
TEST(WifiProvisioning, SecondsVsMillisecondsBugDoc) {
    WifiProvisioning p;
    p.init(true, 0);

    // Если передавать секунды (как было в баге): 60 секунд = значение 60
    // Автомат думает, что прошло 60 мс, а не 60 с.
    p.tick(60);  // 60 мс — ничтожно мало
    EXPECT_EQ(p.state(), WifiProvisioningState::STA_CONNECTING);

    // Правильно — передавать миллисекунды: 60000 мс = 60 с
    p.init(true, 0);
    p.tick(60000);  // 60 с в миллисекундах
    EXPECT_EQ(p.state(), WifiProvisioningState::EMERGENCY_AP);
}
