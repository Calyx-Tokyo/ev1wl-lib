#pragma once

#include "ev1wl/types.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ev1wl {

struct SysexEvent {
  int delta_ticks = 0;
  double delay_ms = 0.0;
  int absolute_ticks = 0;
  std::vector<std::uint8_t> midi_bytes;
  bool roland_checksum_valid = false;
};

struct SmfFile {
  std::string path;
  int size = 0;
  std::string sha256;
  int format_type = 0;
  int ticks_per_quarter = 0;
  int tempo_us_per_quarter = 500000;
  std::vector<std::string> text_events;
  std::vector<SysexEvent> sysex_events;
};

struct SmfFileInfo {
  std::string path;
  int size = 0;
  std::string sha256;
  int sysex_count = 0;
  int checksum_valid_count = 0;
  int checksum_invalid_count = 0;
  double min_sysex_delay_ms = 0.0;
  double max_sysex_delay_ms = 0.0;
  SmfFile smf;
};

struct UpdateFileStatus {
  std::string filename;
  bool found = false;
  std::optional<bool> size_ok;
  std::optional<bool> sha256_ok;
  std::optional<bool> sysex_count_ok;
  std::optional<bool> checksums_ok;
  std::optional<int> actual_size;
  std::optional<std::string> actual_sha256;
  std::optional<int> actual_sysex_count;
  std::optional<int> invalid_checksum_count;
  std::optional<std::string> error;
  std::optional<SmfFileInfo> info;
};

struct ExpectedUpdateFile {
  int size = 0;
  std::string sha256;
  int sysex_count = 0;
};

[[nodiscard]] const std::map<std::string, ExpectedUpdateFile>&
expectedUpdateFiles();

[[nodiscard]] bool rolandChecksumValid(
    const std::vector<std::uint8_t>& midi_bytes);

[[nodiscard]] SmfFile parseSmfFile(const std::string& path);

[[nodiscard]] std::vector<SmfFileInfo> validateUpdateSet(
    const std::string& folder);

[[nodiscard]] std::vector<UpdateFileStatus> validateUpdateSetDetailed(
    const std::string& folder);

}  // namespace ev1wl
