#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "../../components/deye_config/config.hpp"

using namespace deye_config;

class ConfigStoreTest : public ::testing::Test {
protected:
    InMemoryConfigStore store_;
};

TEST_F(ConfigStoreTest, GetMissingKeyReturnsFalse) {
    std::string value;
    EXPECT_FALSE(store_.get("missing", value));
}

TEST_F(ConfigStoreTest, SetAndGetRoundTrip) {
    EXPECT_TRUE(store_.set("web.password", "s3cr3t"));
    std::string value;
    EXPECT_TRUE(store_.get("web.password", value));
    EXPECT_EQ(value, "s3cr3t");
}

TEST_F(ConfigStoreTest, ContainsAndKeys) {
    EXPECT_FALSE(store_.contains("web.password"));
    EXPECT_TRUE(store_.set("web.password", "s3cr3t"));
    EXPECT_TRUE(store_.contains("web.password"));

    auto keys = store_.keys();
    EXPECT_EQ(keys.size(), 1u);
    EXPECT_EQ(keys[0], "web.password");
}

TEST_F(ConfigStoreTest, RemoveKey) {
    EXPECT_TRUE(store_.set("web.password", "s3cr3t"));
    EXPECT_TRUE(store_.remove("web.password"));
    EXPECT_FALSE(store_.contains("web.password"));
    EXPECT_FALSE(store_.remove("web.password"));
}

TEST_F(ConfigStoreTest, EmptyKeyRejected) {
    EXPECT_FALSE(store_.set("", "value"));
    std::string value;
    EXPECT_FALSE(store_.get("", value));
    EXPECT_FALSE(store_.remove(""));
}
