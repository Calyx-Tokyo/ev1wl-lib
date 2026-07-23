#include "ev1wl/smf.hpp"
#include "ev1wl/protocol.hpp"

#include <gtest/gtest.h>

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace {

std::string writeTempFile(const std::string& name,
                          const std::vector<std::uint8_t>& data) {
  const std::string path = name;
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(data.data()),
            static_cast<std::streamsize>(data.size()));
  out.close();
  return path;
}

}  // namespace

TEST(Smf, ExpectedUpdateFilesConstants) {
  const auto& expected = ev1wl::expectedUpdateFiles();
  ASSERT_EQ(expected.size(), 3u);
  EXPECT_EQ(expected.at("_0000001.MID").size, 78967);
  EXPECT_EQ(expected.at("_0000001.MID").sysex_count, 1611);
  EXPECT_EQ(expected.at("_0000002.MID").size, 368);
  EXPECT_EQ(expected.at("_0000003.MID").sysex_count, 3973);
  EXPECT_FALSE(expected.at("_0000001.MID").sha256.empty());
}

TEST(Smf, ParseRejectsNonSmf) {
  const auto path = writeTempFile("ev1wl_bad.mid", {0x00, 0x01, 0x02, 0x03});
  EXPECT_THROW(ev1wl::parseSmfFile(path), ev1wl::SmfParseError);
  std::remove(path.c_str());
}

TEST(Smf, ParseMinimalSmfNoSysex) {
  // Minimal format-0 SMF: MThd + empty-ish MTrk with end-of-track only
  // MThd len=6, format=0, tracks=1, division=480
  // MTrk: delta 0, meta FF 2F 00
  const std::vector<std::uint8_t> data = {
      'M',  'T',  'h',  'd',  0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x01,
      0x01, 0xE0, 'M',  'T',  'r',  'k',  0x00, 0x00, 0x00, 0x04, 0x00, 0xFF,
      0x2F, 0x00,
  };
  const auto path = writeTempFile("ev1wl_minimal.mid", data);
  const auto smf = ev1wl::parseSmfFile(path);
  EXPECT_EQ(smf.format_type, 0);
  EXPECT_EQ(smf.ticks_per_quarter, 480);
  EXPECT_TRUE(smf.sysex_events.empty());
  EXPECT_EQ(smf.sha256.size(), 64u);
  std::remove(path.c_str());
}

TEST(Smf, RolandChecksumValidOnBuiltDt1) {
  const auto msg = ev1wl::buildDt1(0x10000000, {0x00});
  EXPECT_TRUE(ev1wl::rolandChecksumValid(msg));
  auto bad = msg;
  bad[bad.size() - 2] ^= 0x01;
  EXPECT_FALSE(ev1wl::rolandChecksumValid(bad));
}

TEST(Smf, ValidateUpdateSetDetailedMissingFiles) {
  const auto results = ev1wl::validateUpdateSetDetailed(".");
  ASSERT_EQ(results.size(), 3u);
  for (const auto& status : results) {
    EXPECT_FALSE(status.found);
  }
}
