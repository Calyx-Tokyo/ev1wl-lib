#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace ev1wl {

struct Parameter {
  std::string key;
  std::string label;
  int offset;
  int minimum;
  int maximum;
  int initial;
};

struct MidiBlock {
  std::string key;
  std::string label;
  std::uint32_t base;
};

struct ParsedDt1 {
  std::uint8_t device_id;
  std::uint32_t address;
  std::vector<std::uint8_t> data;
};

enum class ErrorCode {
  none = 0,
  busy,
  invalid_argument,
  transport_unavailable,
  transport_failure,
  timeout,
  cancelled,
  protocol_error,
  identity_mismatch,
  verification_failed,
  editor_mode_exit_failed,
};

struct Status {
  ErrorCode code = ErrorCode::none;
  std::string message;

  [[nodiscard]] bool ok() const noexcept { return code == ErrorCode::none; }
  explicit operator bool() const noexcept { return ok(); }

  [[nodiscard]] static Status success() { return {}; }
  [[nodiscard]] static Status failure(ErrorCode error_code,
                                      std::string error_message) {
    return Status{error_code, std::move(error_message)};
  }
};

using ParameterValues = std::map<std::string, int>;
using ConfigValues = std::map<std::string, ParameterValues>;

struct ConfigSnapshot {
  ConfigValues values;
  std::string version;
  int battery = -1;
};

struct ConfigChange {
  std::string block;
  std::string parameter;
  int before = 0;
  int after = 0;
};

struct HandshakeInfo {
  std::vector<std::uint8_t> identity_reply;
  int communication_level = -1;
  int communication_revision = -1;
};

struct HandshakeResult {
  Status status;
  std::optional<HandshakeInfo> value;
};

struct SnapshotResult {
  Status status;
  std::optional<ConfigSnapshot> value;
};

struct WriteResult {
  Status status;
  std::vector<ConfigChange> applied;
  std::optional<ConfigSnapshot> verified_snapshot;
};

class SmfParseError : public std::invalid_argument {
 public:
  using std::invalid_argument::invalid_argument;
};

class UpdateValidationError : public std::invalid_argument {
 public:
  using std::invalid_argument::invalid_argument;
};

}  // namespace ev1wl
