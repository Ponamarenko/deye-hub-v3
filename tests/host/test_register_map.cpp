#include <gtest/gtest.h>
#include "../../components/deye_core/store/store.hpp"
#include "../../components/deye_core/store/register_value.hpp"

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

using namespace deye;

namespace {

struct CsvRow {
    std::string profile;
    std::string address;
    std::string name;
    std::string type;
    std::string count;
    std::string scale;
    std::string unit;
    std::string access;
    std::string source;
    std::string confidence;
    std::string notes;
};

std::vector<std::string> split_csv_line(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    bool in_quotes = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            in_quotes = !in_quotes;
        } else if (c == ',' && !in_quotes) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(cur);
    return out;
}

std::vector<CsvRow> load_registers_csv() {
    // Path to registers CSV passed from CMake via DEYE_REPO_ROOT compile definition.
#ifndef DEYE_REPO_ROOT
#error "DEYE_REPO_ROOT must be defined by CMake (path to repository root)"
#endif
#define DEYE_STRINGIFY_INTERNAL(x) #x
#define DEYE_STRINGIFY(x) DEYE_STRINGIFY_INTERNAL(x)
    std::string csv_path = std::string(DEYE_STRINGIFY(DEYE_REPO_ROOT)) + "/registers/registers.csv";
    std::ifstream in(csv_path);
    EXPECT_TRUE(in.good()) << "registers/registers.csv not found at " << csv_path;
    std::vector<CsvRow> rows;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto cols = split_csv_line(line);
        if (cols.size() != 11) continue;
        if (cols[0] == "profile") continue; // header
        CsvRow r;
        r.profile = cols[0];
        r.address = cols[1];
        r.name = cols[2];
        r.type = cols[3];
        r.count = cols[4];
        r.scale = cols[5];
        r.unit = cols[6];
        r.access = cols[7];
        r.source = cols[8];
        r.confidence = cols[9];
        r.notes = cols[10];
        rows.push_back(r);
    }
    return rows;
}

uint16_t parse_addr(const std::string& s) {
    return static_cast<uint16_t>(std::strtoul(s.c_str(), nullptr, 0));
}

}  // namespace

class RegisterMapTest : public ::testing::Test {
protected:
    void SetUp() override {
        store = std::make_shared<Store>();
        rows = load_registers_csv();
    }

    std::shared_ptr<Store> store;
    std::vector<CsvRow> rows;
};

TEST_F(RegisterMapTest, CsvLoadsAndHasRecords) {
    EXPECT_FALSE(rows.empty());
    // Sanity: known confirmed register present
    bool has_device_type = false;
    for (const auto& r : rows) {
        if (r.address == "0x0000" && r.name == "device_type") has_device_type = true;
    }
    EXPECT_TRUE(has_device_type);
}

TEST_F(RegisterMapTest, NoDuplicateAddressPerProfile) {
    std::unordered_set<std::string> seen;
    for (const auto& r : rows) {
        std::string key = r.profile + ":" + r.address;
        EXPECT_TRUE(seen.insert(key).second) << "duplicate " << key << " (" << r.name << ")";
    }
}

TEST_F(RegisterMapTest, Pv3RegistersPresentOnLp1) {
    bool pv3_v = false;
    bool pv3_a = false;
    bool pv3_w = false;
    for (const auto& r : rows) {
        if (r.profile != "lp1") continue;
        if (r.address == "0x0071" && r.name == "pv3_v") pv3_v = true;
        if (r.address == "0x0072" && r.name == "pv3_a") pv3_a = true;
        if (r.address == "0x00BC" && r.name == "pv3_power_w") pv3_w = true;
    }
    EXPECT_TRUE(pv3_v) << "PV3 voltage 0x0071 missing";
    EXPECT_TRUE(pv3_a) << "PV3 current 0x0072 missing";
    EXPECT_TRUE(pv3_w) << "PV3 power 0x00BC missing";
}

TEST_F(RegisterMapTest, TotalImportIsSingleCombinedEntry) {
    int import_total_count = 0;
    bool has_combined_4e = false;
    bool has_4f_as_freq = false;
    bool has_50_as_import = false;
    for (const auto& r : rows) {
        if (r.profile != "lp1") continue;
        if (r.name == "grid_import_total") {
            import_total_count++;
            if (r.address == "0x004E") has_combined_4e = true;
        }
        if (r.address == "0x004F") has_4f_as_freq = (r.name == "grid_freq_hz");
        if (r.address == "0x0050" && r.name == "grid_import_total") has_50_as_import = true;
    }
    EXPECT_EQ(import_total_count, 1) << "total grid import must be one entry (combined), not duplicated";
    EXPECT_TRUE(has_combined_4e) << "combined total import must be at 0x004E";
    EXPECT_TRUE(has_4f_as_freq) << "0x004F must remain grid frequency, not import total";
    EXPECT_FALSE(has_50_as_import) << "0x0050 must not be a separate grid_import_total entry";
}

TEST_F(RegisterMapTest, ConfidenceIsExplicitAndKnown) {
    const std::unordered_set<std::string> allowed = {"confirmed", "app-map", "unknown"};
    for (const auto& r : rows) {
        if (r.name == "name" && r.confidence == "confidence") continue; // header guard
        EXPECT_FALSE(r.confidence.empty()) << r.name << " missing confidence";
        EXPECT_TRUE(allowed.count(r.confidence) == 1)
            << r.name << " has invalid confidence '" << r.confidence << "'";
    }
}

TEST_F(RegisterMapTest, CriticalRegistersAreConfirmed) {
    // A small set that must never silently downgrade.
    const std::vector<std::string> must_confirmed = {
        "0x0000", "0x0003", "0x003B", "0x004F", "0x0051", "0x0060",
        "0x006D", "0x006E", "0x0096", "0x00B7", "0x00B8", "0x00BE"
    };
    for (const auto& addr : must_confirmed) {
        bool found = false;
        for (const auto& r : rows) {
            if (r.profile == "lp1" && r.address == addr) {
                found = true;
                EXPECT_EQ(r.confidence, "confirmed") << addr << " (" << r.name << ") must be confirmed";
            }
        }
        EXPECT_TRUE(found) << "missing critical register " << addr;
    }
}

TEST_F(RegisterMapTest, NoScaleHeuristicsMarker) {
    // "auto" or "detect" would indicate heuristic scaling; not allowed.
    for (const auto& r : rows) {
        EXPECT_NE(r.scale, "auto") << r.name;
        EXPECT_NE(r.scale, "detect") << r.name;
        EXPECT_NE(r.scale, "heuristic") << r.name;
    }
}

TEST_F(RegisterMapTest, StoreSetAndGetRegisterValue) {
    store->set_register_value(0x0001, 123.45f, Quality::Good);

    const RegisterValue* value = store->get_register_value(0x0001);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->address, 0x0001);
    EXPECT_FLOAT_EQ(value->get_value<float>(), 123.45f);
    EXPECT_EQ(value->quality, Quality::Good);
    EXPECT_TRUE(value->is_valid());
}

TEST_F(RegisterMapTest, StoreBulkLoadFromSnapshot) {
    Store::RegisterMap registers;
    registers[0x006D] = RegisterValue(0x006D, 2850u, Quality::Good, "pv1_v");
    registers[0x006E] = RegisterValue(0x006E, 120u, Quality::Good, "pv1_a");
    registers[0x00AF] = RegisterValue(0x00AF, 3600u, Quality::Good, "inverter_power_w");
    store->restore_snapshot(registers);

    EXPECT_EQ(store->create_snapshot().size(), 3u);
    EXPECT_EQ(store->get_register_value(0x006D)->get_value<uint32_t>(), 2850u);
    EXPECT_EQ(store->get_register_value(0x006E)->get_value<uint32_t>(), 120u);
    EXPECT_EQ(store->get_register_value(0x00AF)->get_value<uint32_t>(), 3600u);
}

TEST_F(RegisterMapTest, UnknownRegisterNotInCsvIsNotFabricated) {
    // A register not in the CSV must not appear in the store unless explicitly set.
    // We do not invent values.
    EXPECT_EQ(store->get_register_value(0xFFFF), nullptr);
    bool found = false;
    for (const auto& r : rows) {
        if (parse_addr(r.address) == 0xFFFF) found = true;
    }
    EXPECT_FALSE(found);
}
