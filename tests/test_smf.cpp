#include "ev1wl/protocol.hpp"
#include "ev1wl/smf.hpp"

#include "test_support.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

std::filesystem::path writeTemp(const std::string& name,
                                const std::vector<std::uint8_t>& data) {
  const auto path = std::filesystem::temp_directory_path() / name;
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  output.write(reinterpret_cast<const char*>(data.data()),
               static_cast<std::streamsize>(data.size()));
  return path;
}

}  // namespace

int main() {
  const auto bad = writeTemp("ev1wl-invalid.mid", {0, 1, 2, 3});
  EV1WL_CHECK_THROWS(ev1wl::SmfParseError,
                     ev1wl::parseSmfFile(bad.string()));
  std::filesystem::remove(bad);

  const std::vector<std::uint8_t> minimal = {
      'M',  'T',  'h',  'd',  0, 0, 0, 6, 0, 0, 0, 1, 1,
      0xE0, 'M',  'T',  'r',  'k', 0, 0, 0, 4, 0, 0xFF, 0x2F, 0};
  const auto good = writeTemp("ev1wl-minimal.mid", minimal);
  const auto parsed = ev1wl::parseSmfFile(good.string());
  EV1WL_CHECK(parsed.format_type == 0);
  EV1WL_CHECK(parsed.ticks_per_quarter == 480);
  EV1WL_CHECK(parsed.sysex_events.empty());
  EV1WL_CHECK(parsed.sha256.size() == 64);
  std::filesystem::remove(good);

  const auto message = ev1wl::buildDt1(ev1wl::kTotalBase, {0});
  EV1WL_CHECK(ev1wl::rolandChecksumValid(message));
  auto corrupt = message;
  corrupt.at(corrupt.size() - 2) ^= 1;
  EV1WL_CHECK(!ev1wl::rolandChecksumValid(corrupt));
  return ev1wl_test::finish();
}
