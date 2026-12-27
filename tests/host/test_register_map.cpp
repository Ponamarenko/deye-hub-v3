#include <gtest/gtest.h>
#include "../../components/deye_core/store/store.hpp"
#include "../../components/deye_core/store/register_value.hpp"

using namespace deye;

class RegisterMapTest : public ::testing::Test {
protected:
    void SetUp() override {
        store = std::make_shared<Store>();
    }

    std::shared_ptr<Store> store;
};

TEST_F(RegisterMapTest, SetAndGetRegisterValue) {
    store->set_register_value(0x0001, 123.45f, Quality::Good);

    const RegisterValue* value = store->get_register_value(0x0001);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->address, 0x0001);
    EXPECT_EQ(value->get_value<float>(), 123.45f);
    EXPECT_EQ(value->quality, Quality::Good);
    EXPECT_TRUE(value->is_valid());
}

TEST_F(RegisterMapTest, SetRegisterValueWithDescription) {
    store->set_register_value(0x0002, 42u, Quality::Good, "Temperature");

    const RegisterValue* value = store->get_register_value(0x0002);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->description, "Temperature");
}

TEST_F(RegisterMapTest, NonExistentRegister) {
    const RegisterValue* value = store->get_register_value(0x9999);
    EXPECT_EQ(value, nullptr);
    EXPECT_FALSE(store->has_register_value(0x9999));
}

TEST_F(RegisterMapTest, UpdateExistingRegister) {
    store->set_register_value(0x0001, 123.45f, Quality::Good);
    store->set_register_value(0x0001, 678.90f, Quality::Uncertain);

    const RegisterValue* value = store->get_register_value(0x0001);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->get_value<float>(), 678.90f);
    EXPECT_EQ(value->quality, Quality::Uncertain);
}

TEST_F(RegisterMapTest, AddAndRetrieveMetadata) {
    RegisterMetadata metadata(0x0001, "Temperature", "°C", 0.1f, "Temperature sensor");
    store->add_metadata(metadata);

    const RegisterMetadata* retrieved = store->get_metadata(0x0001);
    ASSERT_NE(retrieved, nullptr);
    EXPECT_EQ(retrieved->address, 0x0001);
    EXPECT_EQ(retrieved->name, "Temperature");
    EXPECT_EQ(retrieved->unit, "°C");
    EXPECT_FLOAT_EQ(retrieved->scale, 0.1f);
    EXPECT_EQ(retrieved->description, "Temperature sensor");
}

TEST_F(RegisterMapTest, ClearStore) {
    store->set_register_value(0x0001, 123.45f, Quality::Good);
    store->set_register_value(0x0002, 42u, Quality::Good);

    EXPECT_EQ(store->size(), 2);

    store->clear();
    EXPECT_EQ(store->size(), 0);
    EXPECT_FALSE(store->has_register_value(0x0001));
    EXPECT_FALSE(store->has_register_value(0x0002));
}

TEST_F(RegisterMapTest, CreateAndRestoreSnapshot) {
    store->set_register_value(0x0001, 123.45f, Quality::Good);
    store->set_register_value(0x0002, 42u, Quality::Uncertain);

    Store::RegisterMap snapshot = store->create_snapshot();
    EXPECT_EQ(snapshot.size(), 2);

    store->set_register_value(0x0001, 678.90f, Quality::Good);
    store->restore_snapshot(snapshot);

    const RegisterValue* value = store->get_register_value(0x0001);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->get_value<float>(), 123.45f);
}

TEST_F(RegisterMapTest, GetAddressesByQuality) {
    store->set_register_value(0x0001, 123.45f, Quality::Good);
    store->set_register_value(0x0002, 42u, Quality::Uncertain);
    store->set_register_value(0x0003, 100u, Quality::Bad);

    std::vector<uint16_t> good_addresses = store->get_addresses_by_quality(Quality::Good);
    std::vector<uint16_t> uncertain_addresses = store->get_addresses_by_quality(Quality::Uncertain);
    std::vector<uint16_t> bad_addresses = store->get_addresses_by_quality(Quality::Bad);

    EXPECT_EQ(good_addresses.size(), 1);
    EXPECT_EQ(uncertain_addresses.size(), 1);
    EXPECT_EQ(bad_addresses.size(), 1);
    EXPECT_EQ(good_addresses[0], 0x0001);
    EXPECT_EQ(uncertain_addresses[0], 0x0002);
    EXPECT_EQ(bad_addresses[0], 0x0003);
}

TEST_F(RegisterMapTest, Statistics) {
    store->set_register_value(0x0001, 123.45f, Quality::Good);
    store->set_register_value(0x0002, 42u, Quality::Uncertain);
    store->set_register_value(0x0003, 100u, Quality::Bad);
    store->set_register_value(0x0004, 200u, Quality::NotAvailable);

    EXPECT_EQ(store->get_count_by_quality(Quality::Good), 1);
    EXPECT_EQ(store->get_count_by_quality(Quality::Uncertain), 1);
    EXPECT_EQ(store->get_count_by_quality(Quality::Bad), 1);
    EXPECT_EQ(store->get_count_by_quality(Quality::NotAvailable), 1);

    double quality_percentage = store->get_quality_percentage();
    EXPECT_DOUBLE_EQ(quality_percentage, 50.0);
}

TEST_F(RegisterMapTest, GetAllAddresses) {
    store->set_register_value(0x0001, 123.45f, Quality::Good);
    store->set_register_value(0x0002, 42u, Quality::Good);
    store->set_register_value(0x0003, 100u, Quality::Bad);

    std::vector<uint16_t> addresses = store->get_all_addresses();
    EXPECT_EQ(addresses.size(), 3);
}
