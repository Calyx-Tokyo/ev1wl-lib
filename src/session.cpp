#include "ev1wl/session.hpp"

#include "ev1wl/constants.hpp"
#include "ev1wl/parameters.hpp"

#include <algorithm>
#include <exception>

namespace ev1wl {
namespace {

constexpr std::size_t kIdentityMinimumSize = 11;

bool isIdentityReply(const Bytes& message) {
  return message.size() >= kIdentityMinimumSize && message.front() == 0xF0 &&
         message.back() == 0xF7 && message[1] == 0x7E && message[3] == 0x06 &&
         message[4] == 0x02 && message[5] == kRolandId;
}

Status exceptionStatus(const std::exception& error) {
  return Status::failure(ErrorCode::protocol_error, error.what());
}

}  // namespace

class Session::Operation {
 public:
  explicit Operation(Session& session) : session_(session) {
    bool expected = false;
    acquired_ = session_.busy_.compare_exchange_strong(expected, true);
    if (acquired_) {
      session_.cancelled_.store(false);
    }
  }

  ~Operation() {
    if (acquired_) {
      session_.busy_.store(false);
    }
  }

  [[nodiscard]] bool acquired() const noexcept { return acquired_; }

 private:
  Session& session_;
  bool acquired_ = false;
};

Session::Session(IMidiTransport& transport, SessionOptions options)
    : transport_(transport), options_(options) {
  if (options_.request_timeout.count() <= 0) {
    options_.request_timeout = std::chrono::milliseconds(3000);
  }
  if (options_.maximum_unrelated_messages == 0) {
    options_.maximum_unrelated_messages = 1;
  }
}

Session::~Session() { disconnect(); }

Status Session::ensureOpen() {
  if (cancelled_.load()) {
    return Status::failure(ErrorCode::cancelled, "operation cancelled");
  }
  if (transport_.isOpen()) {
    return Status::success();
  }
  const Status status = transport_.open();
  if (!status.ok()) {
    return Status::failure(
        status.code == ErrorCode::none ? ErrorCode::transport_unavailable
                                       : status.code,
        status.message.empty() ? "MIDI transport could not be opened"
                               : status.message);
  }
  if (!transport_.isOpen()) {
    return Status::failure(ErrorCode::transport_unavailable,
                           "MIDI transport reported success without opening");
  }
  return Status::success();
}

Status Session::send(const Bytes& message) {
  if (cancelled_.load()) {
    return Status::failure(ErrorCode::cancelled, "operation cancelled");
  }
  const Status status = transport_.send(message);
  if (!status.ok()) {
    return Status::failure(
        status.code == ErrorCode::none ? ErrorCode::transport_failure
                                       : status.code,
        status.message.empty() ? "MIDI transport send failed" : status.message);
  }
  return Status::success();
}

ReceiveResult Session::receiveMatching(std::uint32_t address,
                                       std::chrono::milliseconds timeout) {
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  std::size_t unrelated = 0;
  while (std::chrono::steady_clock::now() < deadline) {
    if (cancelled_.load()) {
      return {Status::failure(ErrorCode::cancelled, "operation cancelled"), {}};
    }
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
        deadline - std::chrono::steady_clock::now());
    ReceiveResult received = transport_.receive(
        std::max(remaining, std::chrono::milliseconds(1)));
    if (!received.status.ok()) {
      return received;
    }
    try {
      const ParsedDt1 parsed = parseDt1(received.message);
      if (parsed.address == address) {
        return {Status::success(), parsed.data};
      }
    } catch (const std::invalid_argument& error) {
      if (received.message.size() > 1 && received.message.front() == 0xF0 &&
          received.message[1] == kRolandId) {
        return {exceptionStatus(error), {}};
      }
    }
    if (++unrelated > options_.maximum_unrelated_messages) {
      return {Status::failure(ErrorCode::protocol_error,
                              "too many unrelated MIDI messages while waiting"),
              {}};
    }
  }
  return {Status::failure(ErrorCode::timeout, "EV-1-WL response timed out"), {}};
}

HandshakeResult Session::handshakeInternal() {
  Status status = ensureOpen();
  if (!status.ok()) {
    return {status, std::nullopt};
  }

  status = send(Bytes(kIdentityRequest.begin(), kIdentityRequest.end()));
  if (!status.ok()) {
    return {status, std::nullopt};
  }

  const auto deadline = std::chrono::steady_clock::now() + options_.request_timeout;
  Bytes identity;
  std::size_t unrelated = 0;
  while (std::chrono::steady_clock::now() < deadline) {
    if (cancelled_.load()) {
      return {Status::failure(ErrorCode::cancelled, "operation cancelled"),
              std::nullopt};
    }
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
        deadline - std::chrono::steady_clock::now());
    ReceiveResult received = transport_.receive(
        std::max(remaining, std::chrono::milliseconds(1)));
    if (!received.status.ok()) {
      return {received.status, std::nullopt};
    }
    if (isIdentityReply(received.message)) {
      identity = std::move(received.message);
      break;
    }
    if (++unrelated > options_.maximum_unrelated_messages) {
      return {Status::failure(ErrorCode::identity_mismatch,
                              "EV-1-WL identity reply was not received"),
              std::nullopt};
    }
  }
  if (identity.empty()) {
    return {Status::failure(ErrorCode::timeout,
                            "EV-1-WL identity reply timed out"),
            std::nullopt};
  }

  HandshakeInfo info;
  info.identity_reply = std::move(identity);
  status = enterEditorMode(info);
  if (!status.ok()) {
    const Status finalized = finalizeEditorMode(status);
    return {finalized, std::nullopt};
  }
  status = finalizeEditorMode(Status::success());
  if (!status.ok()) {
    return {status, std::nullopt};
  }
  return {Status::success(), std::move(info)};
}

Status Session::enterEditorMode(HandshakeInfo& info) {
  Status status = send(buildRq1(kEditorCommunicationLevelAddress, 1));
  if (!status.ok()) {
    return status;
  }
  ReceiveResult level =
      receiveMatching(kEditorCommunicationLevelAddress, options_.request_timeout);
  if (!level.status.ok() || level.message.size() != 1) {
    return level.status.ok()
               ? Status::failure(ErrorCode::protocol_error,
                                 "invalid editor communication level response")
               : level.status;
  }
  info.communication_level = level.message.front();

  status = send(buildDt1(kEditorCommunicationModeAddress, {1}));
  if (!status.ok()) {
    return status;
  }
  editor_mode_active_ = true;

  status = send(buildRq1(kEditorCommunicationRevisionAddress, 1));
  if (!status.ok()) {
    return status;
  }
  ReceiveResult revision = receiveMatching(kEditorCommunicationRevisionAddress,
                                           options_.request_timeout);
  if (!revision.status.ok() || revision.message.size() != 1) {
    return revision.status.ok()
               ? Status::failure(ErrorCode::protocol_error,
                                 "invalid editor communication revision response")
               : revision.status;
  }
  info.communication_revision = revision.message.front();
  return Status::success();
}

Status Session::exitEditorMode() {
  if (!editor_mode_active_) {
    return Status::success();
  }
  const Status status = transport_.send(
      buildDt1(kEditorCommunicationModeAddress, {0}));
  editor_mode_active_ = false;
  if (!status.ok()) {
    return Status::failure(ErrorCode::editor_mode_exit_failed,
                           status.message.empty()
                               ? "failed to leave EV-1-WL editor mode"
                               : status.message);
  }
  return Status::success();
}

Status Session::finalizeEditorMode(const Status& operation_status) {
  const Status exit_status = exitEditorMode();
  if (!exit_status.ok()) {
    std::string message = exit_status.message;
    if (!operation_status.ok() && !operation_status.message.empty()) {
      message += "; original operation error: " + operation_status.message;
    }
    return Status::failure(ErrorCode::editor_mode_exit_failed, std::move(message));
  }
  return operation_status;
}

HandshakeResult Session::handshake() {
  Operation operation(*this);
  if (!operation.acquired()) {
    return {Status::failure(ErrorCode::busy, "another EV-1-WL operation is active"),
            std::nullopt};
  }
  return handshakeInternal();
}

SnapshotResult Session::readSnapshotInEditorMode() {
  ConfigSnapshot snapshot;
  for (const std::string_view block : allBlocks()) {
    const auto& parameters = parametersForBlock(block);
    const std::uint32_t base = block == "Total"
                                   ? kTotalBase
                                   : midiBlocks().at(std::string(block)).base;
    Status status = send(buildRq1(base, static_cast<std::uint32_t>(parameters.size())));
    if (!status.ok()) {
      return {status, std::nullopt};
    }
    ReceiveResult response = receiveMatching(base, options_.request_timeout);
    if (!response.status.ok()) {
      return {response.status, std::nullopt};
    }
    if (response.message.size() != parameters.size()) {
      return {Status::failure(ErrorCode::protocol_error,
                              "configuration block length mismatch: " +
                                  std::string(block)),
              std::nullopt};
    }
    ParameterValues values;
    for (const auto& parameter : parameters) {
      const int value = response.message.at(static_cast<std::size_t>(parameter.offset));
      if (value < parameter.minimum || value > parameter.maximum) {
        return {Status::failure(ErrorCode::protocol_error,
                                "device returned out-of-range parameter: " +
                                    std::string(block) + "/" + parameter.key),
                std::nullopt};
      }
      values.emplace(parameter.key, value);
    }
    snapshot.values.emplace(std::string(block), std::move(values));
  }

  Status status = send(buildRq1(kVersionAddress, 3));
  if (!status.ok()) {
    return {status, std::nullopt};
  }
  ReceiveResult version = receiveMatching(kVersionAddress, options_.request_timeout);
  if (!version.status.ok() || version.message.size() < 3) {
    return {version.status.ok()
                ? Status::failure(ErrorCode::protocol_error,
                                  "invalid EV-1-WL version response")
                : version.status,
            std::nullopt};
  }
  snapshot.version = formatVersion(version.message, true);

  status = send(buildRq1(kBatteryAddress, 1));
  if (!status.ok()) {
    return {status, std::nullopt};
  }
  ReceiveResult battery = receiveMatching(kBatteryAddress, options_.request_timeout);
  if (!battery.status.ok() || battery.message.size() != 1) {
    return {battery.status.ok()
                ? Status::failure(ErrorCode::protocol_error,
                                  "invalid EV-1-WL battery response")
                : battery.status,
            std::nullopt};
  }
  snapshot.battery = battery.message.front();
  return {Status::success(), std::move(snapshot)};
}

SnapshotResult Session::readSnapshot() {
  Operation operation(*this);
  if (!operation.acquired()) {
    return {Status::failure(ErrorCode::busy, "another EV-1-WL operation is active"),
            std::nullopt};
  }
  HandshakeResult identified = handshakeInternal();
  if (!identified.status.ok()) {
    return {identified.status, std::nullopt};
  }
  HandshakeInfo info;
  Status status = enterEditorMode(info);
  if (!status.ok()) {
    return {finalizeEditorMode(status), std::nullopt};
  }
  SnapshotResult result = readSnapshotInEditorMode();
  result.status = finalizeEditorMode(result.status);
  if (!result.status.ok()) {
    result.value.reset();
  }
  return result;
}

WriteResult Session::writeDiff(const ConfigValues& desired) {
  Operation operation(*this);
  if (!operation.acquired()) {
    return {Status::failure(ErrorCode::busy, "another EV-1-WL operation is active"),
            {}, std::nullopt};
  }
  Status status = validateConfigValues(desired);
  if (!status.ok()) {
    return {status, {}, std::nullopt};
  }
  HandshakeResult identified = handshakeInternal();
  if (!identified.status.ok()) {
    return {identified.status, {}, std::nullopt};
  }
  HandshakeInfo info;
  status = enterEditorMode(info);
  if (!status.ok()) {
    return {finalizeEditorMode(status), {}, std::nullopt};
  }

  SnapshotResult current = readSnapshotInEditorMode();
  if (!current.status.ok() || !current.value.has_value()) {
    return {finalizeEditorMode(current.status), {}, std::nullopt};
  }

  std::vector<ConfigChange> applied;
  for (const std::string_view block : allBlocks()) {
    for (const auto& parameter : parametersForBlock(block)) {
      const int before = current.value->values.at(std::string(block)).at(parameter.key);
      const int after = desired.at(std::string(block)).at(parameter.key);
      if (before == after) {
        continue;
      }
      const std::uint32_t address = blockAddress(block, parameter);
      status = send(buildDt1(address, {static_cast<std::uint8_t>(after)}));
      if (!status.ok()) {
        return {finalizeEditorMode(status), std::move(applied), std::nullopt};
      }
      status = send(buildRq1(address, 1));
      if (!status.ok()) {
        return {finalizeEditorMode(status), std::move(applied), std::nullopt};
      }
      ReceiveResult verified = receiveMatching(address, options_.request_timeout);
      if (!verified.status.ok()) {
        return {finalizeEditorMode(verified.status), std::move(applied),
                std::nullopt};
      }
      if (verified.message.size() != 1 || verified.message.front() != after) {
        return {finalizeEditorMode(Status::failure(
                    ErrorCode::verification_failed,
                    "read-back verification failed: " + std::string(block) + "/" +
                        parameter.key)),
                std::move(applied), std::nullopt};
      }
      current.value->values.at(std::string(block)).at(parameter.key) = after;
      applied.push_back(
          ConfigChange{std::string(block), parameter.key, before, after});
    }
  }

  status = finalizeEditorMode(Status::success());
  if (!status.ok()) {
    return {status, std::move(applied), std::nullopt};
  }
  return {Status::success(), std::move(applied), std::move(current.value)};
}

void Session::cancel() noexcept {
  cancelled_.store(true);
  transport_.cancel();
}

void Session::disconnect() noexcept {
  if (editor_mode_active_ && transport_.isOpen()) {
    (void)exitEditorMode();
  }
  transport_.close();
}

bool Session::busy() const noexcept { return busy_.load(); }

}  // namespace ev1wl
