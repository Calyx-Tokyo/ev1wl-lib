#include "ev1wl/smf.hpp"

#include "detail/sha256.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <string>
#include <tuple>
#include <utility>

namespace ev1wl {
namespace {

constexpr std::uintmax_t kMaximumSmfFileBytes = 32U * 1024U * 1024U;
constexpr int kMaximumTrackCount = 256;
constexpr std::size_t kMaximumEvents = 1'000'000;

std::string basenameOf(const std::string& path) {
  const auto pos = path.find_last_of("/\\");
  if (pos == std::string::npos) {
    return path;
  }
  return path.substr(pos + 1);
}

std::string joinPath(const std::string& folder, const std::string& filename) {
  if (folder.empty()) {
    return filename;
  }
  const char last = folder.back();
  if (last == '/' || last == '\\') {
    return folder + filename;
  }
#ifdef _WIN32
  return folder + '\\' + filename;
#else
  return folder + '/' + filename;
#endif
}

std::vector<std::uint8_t> readFileBytes(const std::string& path) {
  std::error_code file_error;
  const std::uintmax_t expected_size =
      std::filesystem::file_size(path, file_error);
  if (file_error) {
    throw SmfParseError("cannot stat file: " + path);
  }
  if (expected_size > kMaximumSmfFileBytes) {
    throw SmfParseError("SMF exceeds 32 MiB safety limit: " + path);
  }
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    throw SmfParseError("cannot open file: " + path);
  }
  std::vector<std::uint8_t> bytes;
  bytes.reserve(static_cast<std::size_t>(expected_size));
  bytes.assign(std::istreambuf_iterator<char>(in),
               std::istreambuf_iterator<char>());
  if (bytes.size() != expected_size) {
    throw SmfParseError("SMF changed while being read: " + path);
  }
  return bytes;
}

std::pair<int, std::size_t> readVlq(const std::vector<std::uint8_t>& data,
                                    std::size_t offset) {
  int value = 0;
  for (int i = 0; i < 4; ++i) {
    if (offset >= data.size()) {
      throw SmfParseError("Unexpected EOF while reading variable-length quantity");
    }
    const std::uint8_t byte = data[offset++];
    value = (value << 7) | (byte & 0x7F);
    if ((byte & 0x80) == 0) {
      return {value, offset};
    }
  }
  throw SmfParseError("Invalid variable-length quantity");
}

std::uint16_t readBe16(const std::vector<std::uint8_t>& data, std::size_t offset) {
  if (offset + 2 > data.size()) {
    throw SmfParseError("Unexpected EOF while reading 16-bit value");
  }
  return static_cast<std::uint16_t>((data[offset] << 8) | data[offset + 1]);
}

std::uint32_t readBe32(const std::vector<std::uint8_t>& data, std::size_t offset) {
  if (offset + 4 > data.size()) {
    throw SmfParseError("Unexpected EOF while reading 32-bit value");
  }
  return (static_cast<std::uint32_t>(data[offset]) << 24) |
         (static_cast<std::uint32_t>(data[offset + 1]) << 16) |
         (static_cast<std::uint32_t>(data[offset + 2]) << 8) |
         static_cast<std::uint32_t>(data[offset + 3]);
}

bool fileExists(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return static_cast<bool>(in);
}

int fileSize(const std::string& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) {
    return 0;
  }
  const std::streampos size = in.tellg();
  if (size < 0 || static_cast<std::uintmax_t>(size) >
                      static_cast<std::uintmax_t>(std::numeric_limits<int>::max())) {
    return 0;
  }
  return static_cast<int>(size);
}

}  // namespace

const std::map<std::string, ExpectedUpdateFile>& expectedUpdateFiles() {
  static const std::map<std::string, ExpectedUpdateFile> expected = {
      {"_0000001.MID",
       {78967,
        "80ed46a786fb846adbadec4eac72a99c27e4373b0f51abd8f17857caebb79adc", 1611}},
      {"_0000002.MID",
       {368,
        "f099cb0819c96bc63168c3a5e1dcb05858c773d831aa6d5ee368f649b658b856", 7}},
      {"_0000003.MID",
       {194728,
        "c36bfa0970347c8bfa7e429dfa8f7de6ee93e9b0e187afc7087c2650a0d6e628", 3973}},
  };
  return expected;
}

bool rolandChecksumValid(const std::vector<std::uint8_t>& midi_bytes) {
  if (midi_bytes.size() < 15 || midi_bytes.front() != 0xF0 ||
      midi_bytes.back() != 0xF7) {
    return false;
  }
  const std::vector<std::uint8_t> payload(midi_bytes.begin() + 1,
                                          midi_bytes.end() - 1);
  if (payload.size() < 13) {
    return false;
  }
  if (payload[0] != 0x41 || payload[7] != 0x12) {
    return false;
  }
  unsigned sum = 0;
  for (std::size_t i = 8; i + 1 < payload.size(); ++i) {
    sum += payload[i];
  }
  const std::uint8_t expected =
      static_cast<std::uint8_t>((128 - (sum & 0x7F)) & 0x7F);
  return expected == payload.back();
}

SmfFile parseSmfFile(const std::string& path) {
  const auto data = readFileBytes(path);
  const std::string name = basenameOf(path);

  if (data.size() < 14 || data[0] != 'M' || data[1] != 'T' || data[2] != 'h' ||
      data[3] != 'd') {
    throw SmfParseError(name + ": not a Standard MIDI File");
  }

  const std::uint32_t header_len = readBe32(data, 4);
  if (header_len < 6) {
    throw SmfParseError(name + ": invalid MThd length " +
                        std::to_string(header_len));
  }

  const int format_type = readBe16(data, 8);
  const int track_count = readBe16(data, 10);
  const int division = readBe16(data, 12);
  if (format_type > 1) {
    throw SmfParseError(name + ": only SMF format 0 and 1 are supported");
  }
  if ((division & 0x8000) != 0) {
    throw SmfParseError(name + ": SMPTE time division is not supported");
  }
  if (division == 0) {
    throw SmfParseError(name + ": zero ticks-per-quarter division");
  }

  if (header_len > data.size() - 8U) {
    throw SmfParseError(name + ": truncated MThd chunk");
  }
  std::size_t offset = 8U + static_cast<std::size_t>(header_len);
  if (track_count < 1 || track_count > kMaximumTrackCount) {
    throw SmfParseError(name + ": invalid MIDI track count");
  }

  int tempo_us_per_quarter = 500000;
  int current_tempo = tempo_us_per_quarter;
  std::vector<std::string> text_events;
  std::vector<SysexEvent> sysex_events;
  std::size_t event_count = 0;

  for (int track_index = 0; track_index < track_count; ++track_index) {
    (void)track_index;
    int absolute_ticks = 0;
    if (offset + 8 > data.size() || data[offset] != 'M' ||
        data[offset + 1] != 'T' || data[offset + 2] != 'r' ||
        data[offset + 3] != 'k') {
      throw SmfParseError(name + ": missing MTrk chunk");
    }
    const std::uint32_t track_len = readBe32(data, offset + 4);
    offset += 8;
    if (track_len > data.size() - offset) {
      throw SmfParseError(name + ": truncated MTrk chunk");
    }
    const std::size_t track_end = offset + static_cast<std::size_t>(track_len);

    std::optional<std::uint8_t> running_status;
    while (offset < track_end) {
      if (++event_count > kMaximumEvents) {
        throw SmfParseError(name + ": event count exceeds safety limit");
      }
      int delta_ticks = 0;
      std::tie(delta_ticks, offset) = readVlq(data, offset);
      const double delay_ms =
          static_cast<double>(delta_ticks) * current_tempo /
          static_cast<double>(division) / 1000.0;
      absolute_ticks += delta_ticks;
      if (offset >= track_end) {
        throw SmfParseError(name + ": truncated event");
      }

      std::uint8_t status = data[offset];
      if (status < 0x80) {
        if (!running_status.has_value()) {
          throw SmfParseError(name +
                              ": running status without previous status");
        }
        status = *running_status;
      } else {
        ++offset;
        if (status < 0xF0) {
          running_status = status;
        }
      }

      if (status == 0xFF) {
        running_status.reset();
        if (offset >= track_end) {
          throw SmfParseError(name + ": truncated meta event");
        }
        const std::uint8_t meta_type = data[offset++];
        int length = 0;
        std::tie(length, offset) = readVlq(data, offset);
        if (length < 0 || static_cast<std::size_t>(length) > track_end - offset) {
          throw SmfParseError(name + ": truncated meta payload");
        }
        const std::vector<std::uint8_t> payload(
            data.begin() + static_cast<std::ptrdiff_t>(offset),
            data.begin() + static_cast<std::ptrdiff_t>(offset + length));
        offset += static_cast<std::size_t>(length);

        if (meta_type == 0x51 && length == 3) {
          current_tempo = (static_cast<int>(payload[0]) << 16) |
                          (static_cast<int>(payload[1]) << 8) |
                          static_cast<int>(payload[2]);
          tempo_us_per_quarter = current_tempo;
        } else if (meta_type == 0x01 || meta_type == 0x02 || meta_type == 0x03) {
          text_events.emplace_back(payload.begin(), payload.end());
        } else if (meta_type == 0x2F) {
          break;
        }
        continue;
      }

      if (status == 0xF0 || status == 0xF7) {
        int length = 0;
        std::tie(length, offset) = readVlq(data, offset);
        if (length < 0 || static_cast<std::size_t>(length) > track_end - offset) {
          throw SmfParseError(name + ": truncated SysEx payload");
        }
        std::vector<std::uint8_t> midi_bytes;
        if (status == 0xF0) {
          midi_bytes.push_back(0xF0);
        }
        midi_bytes.insert(
            midi_bytes.end(),
            data.begin() + static_cast<std::ptrdiff_t>(offset),
            data.begin() + static_cast<std::ptrdiff_t>(offset + length));
        offset += static_cast<std::size_t>(length);

        SysexEvent event;
        event.delta_ticks = delta_ticks;
        event.delay_ms = delay_ms;
        event.absolute_ticks = absolute_ticks;
        event.midi_bytes = std::move(midi_bytes);
        event.roland_checksum_valid = rolandChecksumValid(event.midi_bytes);
        sysex_events.push_back(std::move(event));
        running_status.reset();
        continue;
      }

      int data_len = 0;
      if (status >= 0xF0) {
        if (status == 0xF1 || status == 0xF3) {
          data_len = 1;
        } else if (status == 0xF2) {
          data_len = 2;
        } else {
          data_len = 0;
        }
      } else {
        data_len = (status >= 0xC0 && status <= 0xDF) ? 1 : 2;
      }
      if (data_len < 0 || static_cast<std::size_t>(data_len) > track_end - offset) {
        throw SmfParseError(name + ": truncated MIDI event");
      }
      offset += static_cast<std::size_t>(data_len);
    }

    offset = track_end;
  }

  SmfFile smf;
  smf.path = path;
  smf.size = fileSize(path);
  smf.sha256 = detail::sha256FileHex(path);
  smf.format_type = format_type;
  smf.ticks_per_quarter = division;
  smf.tempo_us_per_quarter = tempo_us_per_quarter;
  smf.text_events = std::move(text_events);
  smf.sysex_events = std::move(sysex_events);
  return smf;
}

std::vector<SmfFileInfo> validateUpdateSet(const std::string& folder) {
  std::vector<SmfFileInfo> validated;
  for (const auto& [filename, expected] : expectedUpdateFiles()) {
    const std::string path = joinPath(folder, filename);
    if (!fileExists(path)) {
      throw UpdateValidationError("Missing update file: " + filename);
    }

    SmfFile smf = parseSmfFile(path);
    if (smf.size != expected.size) {
      throw UpdateValidationError(filename + ": size mismatch " +
                                  std::to_string(smf.size));
    }
    if (smf.sha256 != expected.sha256) {
      throw UpdateValidationError(filename + ": SHA-256 mismatch " + smf.sha256);
    }
    if (static_cast<int>(smf.sysex_events.size()) != expected.sysex_count) {
      throw UpdateValidationError(
          filename + ": SysEx count mismatch " +
          std::to_string(smf.sysex_events.size()));
    }

    int valid_count = 0;
    for (const auto& event : smf.sysex_events) {
      if (event.roland_checksum_valid) {
        ++valid_count;
      }
    }
    const int invalid_count =
        static_cast<int>(smf.sysex_events.size()) - valid_count;
    if (invalid_count != 0) {
      throw UpdateValidationError(filename + ": " +
                                  std::to_string(invalid_count) +
                                  " invalid Roland checksums");
    }

    double min_delay = std::numeric_limits<double>::infinity();
    double max_delay = -std::numeric_limits<double>::infinity();
    for (const auto& event : smf.sysex_events) {
      min_delay = std::min(min_delay, event.delay_ms);
      max_delay = std::max(max_delay, event.delay_ms);
    }

    SmfFileInfo info;
    info.path = path;
    info.size = smf.size;
    info.sha256 = smf.sha256;
    info.sysex_count = static_cast<int>(smf.sysex_events.size());
    info.checksum_valid_count = valid_count;
    info.checksum_invalid_count = invalid_count;
    info.min_sysex_delay_ms = min_delay;
    info.max_sysex_delay_ms = max_delay;
    info.smf = std::move(smf);
    validated.push_back(std::move(info));
  }
  return validated;
}

std::vector<UpdateFileStatus> validateUpdateSetDetailed(
    const std::string& folder) {
  std::vector<UpdateFileStatus> results;
  for (const auto& [filename, expected] : expectedUpdateFiles()) {
    const std::string path = joinPath(folder, filename);
    if (!fileExists(path)) {
      UpdateFileStatus status;
      status.filename = filename;
      status.found = false;
      status.error = "file not found";
      results.push_back(std::move(status));
      continue;
    }

    SmfFile smf;
    try {
      smf = parseSmfFile(path);
    } catch (const SmfParseError& exc) {
      UpdateFileStatus status;
      status.filename = filename;
      status.found = true;
      status.error = exc.what();
      results.push_back(std::move(status));
      continue;
    }

    const bool size_ok = smf.size == expected.size;
    const bool sha256_ok = smf.sha256 == expected.sha256;
    const bool sysex_count_ok =
        static_cast<int>(smf.sysex_events.size()) == expected.sysex_count;
    int valid_count = 0;
    for (const auto& e : smf.sysex_events) {
      if (e.roland_checksum_valid) {
        ++valid_count;
      }
    }
    const int invalid_count =
        static_cast<int>(smf.sysex_events.size()) - valid_count;

    double min_delay = 0.0;
    double max_delay = 0.0;
    if (!smf.sysex_events.empty()) {
      min_delay = std::numeric_limits<double>::infinity();
      max_delay = -std::numeric_limits<double>::infinity();
      for (const auto& e : smf.sysex_events) {
        min_delay = std::min(min_delay, e.delay_ms);
        max_delay = std::max(max_delay, e.delay_ms);
      }
    }

    SmfFileInfo info;
    info.path = path;
    info.size = smf.size;
    info.sha256 = smf.sha256;
    info.sysex_count = static_cast<int>(smf.sysex_events.size());
    info.checksum_valid_count = valid_count;
    info.checksum_invalid_count = invalid_count;
    info.min_sysex_delay_ms = min_delay;
    info.max_sysex_delay_ms = max_delay;
    info.smf = smf;

    UpdateFileStatus status;
    status.filename = filename;
    status.found = true;
    status.size_ok = size_ok;
    status.sha256_ok = sha256_ok;
    status.sysex_count_ok = sysex_count_ok;
    status.checksums_ok = (invalid_count == 0);
    status.actual_size = smf.size;
    status.actual_sha256 = smf.sha256;
    status.actual_sysex_count = static_cast<int>(smf.sysex_events.size());
    status.invalid_checksum_count = invalid_count;
    status.info = std::move(info);
    results.push_back(std::move(status));
  }
  return results;
}

}  // namespace ev1wl
