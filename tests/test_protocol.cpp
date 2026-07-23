#include "ev1wl/protocol.hpp"
#include "ev1wl/parameters.hpp"
#include "ev1wl/constants.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

using ev1wl::Bytes;

TEST(Protocol, RolandChecksumKnownValue) {
  // address 0x10000000 + one data byte 0x00 → checksum over those 5 bytes
  const Bytes region = {0x10, 0x00, 0x00, 0x00, 0x00};
  EXPECT_EQ(ev1wl::rolandChecksum(region), 0x70);
}

TEST(Protocol, BuildParseDt1RoundTrip) {
  const Bytes data = {0x05, 0x00, 0x04};
  const Bytes msg = ev1wl::buildDt1(ev1wl::kTotalBase + 1, data);
  const auto parsed = ev1wl::parseDt1(msg);
  EXPECT_EQ(parsed.device_id, ev1wl::kDeviceId);
  EXPECT_EQ(parsed.address, ev1wl::kTotalBase + 1);
  EXPECT_EQ(parsed.data, data);
}

TEST(Protocol, BuildRq1Structure) {
  const Bytes msg = ev1wl::buildRq1(ev1wl::kVersionAddress, 3);
  ASSERT_GE(msg.size(), 15u);
  EXPECT_EQ(msg.front(), 0xF0);
  EXPECT_EQ(msg.back(), 0xF7);
  EXPECT_EQ(msg[1], ev1wl::kRolandId);
  EXPECT_EQ(msg[2], ev1wl::kDeviceId);
  EXPECT_EQ(msg[8], ev1wl::kRq1);
}

TEST(Protocol, ParseDt1RejectsBadChecksum) {
  Bytes msg = ev1wl::buildDt1(ev1wl::kTotalBase, {0x01});
  msg[msg.size() - 2] ^= 0x01;
  EXPECT_THROW(ev1wl::parseDt1(msg), std::invalid_argument);
}

TEST(Protocol, ParseDt1RejectsIncomplete) {
  EXPECT_THROW(ev1wl::parseDt1(Bytes{0xF0, 0xF7}), std::invalid_argument);
}

TEST(Protocol, BuildDt1RejectsHighBit) {
  EXPECT_THROW(ev1wl::buildDt1(ev1wl::kTotalBase, {0x80}),
               std::invalid_argument);
}

TEST(Protocol, FormatVersion) {
  EXPECT_EQ(ev1wl::formatVersion({1, 2, 3}), "1.02");
  EXPECT_EQ(ev1wl::formatVersion({1, 2, 3}, true), "1.02.3");
  EXPECT_EQ(ev1wl::formatVersion({}), "-");
}

TEST(Parameters, DefaultsAndClamp) {
  const auto defs = ev1wl::defaults();
  ASSERT_TRUE(defs.count("Total") != 0);
  EXPECT_EQ(defs.at("Total").at("exp_sw_led_color"), 5);
  ASSERT_TRUE(defs.count("Bluetooth") != 0);
  EXPECT_EQ(defs.at("Bluetooth").at("exp_off_max"), 127);

  const auto& param = ev1wl::totalParameters().at(1);  // exp_sw_led_color 0..6
  EXPECT_EQ(ev1wl::clampParameter(param, 99), 6);
  EXPECT_EQ(ev1wl::clampParameter(param, -1), 0);
}

TEST(Parameters, BlockAddress) {
  const auto& color = ev1wl::totalParameters().at(1);
  EXPECT_EQ(ev1wl::blockAddress("Total", color), ev1wl::kTotalBase + 1);
  const auto& cc = ev1wl::midiParameters().front();
  EXPECT_EQ(ev1wl::blockAddress("USB", cc), ev1wl::kUsbBase);
}
