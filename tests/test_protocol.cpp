#include "ev1wl/constants.hpp"
#include "ev1wl/parameters.hpp"
#include "ev1wl/protocol.hpp"
#include "ev1wl/session.hpp"

#include "test_support.hpp"

#include <chrono>
#include <deque>
#include <map>
#include <stdexcept>
#include <utility>

namespace {

using ev1wl::Bytes;

std::uint32_t addressFromMessage(const Bytes& message) {
  if (message.size() < 13) {
    throw std::invalid_argument("short protocol message");
  }
  return (static_cast<std::uint32_t>(message[9]) << 24U) |
         (static_cast<std::uint32_t>(message[10]) << 16U) |
         (static_cast<std::uint32_t>(message[11]) << 8U) |
         static_cast<std::uint32_t>(message[12]);
}

class RecordedTransport final : public ev1wl::IMidiTransport {
 public:
  RecordedTransport() : values_(ev1wl::defaults()) {}

  ev1wl::Status open() override {
    open_ = true;
    return ev1wl::Status::success();
  }

  bool isOpen() const noexcept override { return open_; }

  ev1wl::Status send(const Bytes& message) override {
    if (!open_) {
      return ev1wl::Status::failure(ev1wl::ErrorCode::transport_unavailable,
                                    "recorded transport is closed");
    }
    sent_.push_back(message);
    if (message == Bytes(ev1wl::kIdentityRequest.begin(),
                         ev1wl::kIdentityRequest.end())) {
      received_.push_back(
          {0xF0, 0x7E, 0x10, 0x06, 0x02, 0x41, 0x00, 0x00, 0x00, 0x00,
           0x10, 0x01, 0x00, 0xF7});
      return ev1wl::Status::success();
    }
    if (message.size() < 14 || message[8] == ev1wl::kRq1) {
      if (message.size() < 17) {
        return ev1wl::Status::failure(ev1wl::ErrorCode::protocol_error,
                                      "invalid recorded RQ1");
      }
      const std::uint32_t address = addressFromMessage(message);
      const std::uint32_t size =
          (static_cast<std::uint32_t>(message[13]) << 24U) |
          (static_cast<std::uint32_t>(message[14]) << 16U) |
          (static_cast<std::uint32_t>(message[15]) << 8U) |
          static_cast<std::uint32_t>(message[16]);
      received_.push_back(ev1wl::buildDt1(address, read(address, size)));
      return ev1wl::Status::success();
    }
    try {
      const ev1wl::ParsedDt1 parsed = ev1wl::parseDt1(message);
      if (parsed.address == ev1wl::kEditorCommunicationModeAddress) {
        editor_mode_ = parsed.data.at(0) != 0;
      } else if (parsed.data.size() == 1) {
        write(parsed.address, parsed.data.front());
      }
    } catch (const std::exception& error) {
      return ev1wl::Status::failure(ev1wl::ErrorCode::protocol_error,
                                    error.what());
    }
    return ev1wl::Status::success();
  }

  ev1wl::ReceiveResult receive(std::chrono::milliseconds) override {
    if (cancelled_) {
      return {ev1wl::Status::failure(ev1wl::ErrorCode::cancelled, "cancelled"),
              {}};
    }
    if (received_.empty()) {
      return {ev1wl::Status::failure(ev1wl::ErrorCode::timeout,
                                     "recorded transcript exhausted"),
              {}};
    }
    Bytes message = std::move(received_.front());
    received_.pop_front();
    return {ev1wl::Status::success(), std::move(message)};
  }

  void cancel() noexcept override { cancelled_ = true; }
  void close() noexcept override { open_ = false; }

  bool editorMode() const noexcept { return editor_mode_; }
  const ev1wl::ConfigValues& values() const noexcept { return values_; }

 private:
  Bytes read(std::uint32_t address, std::uint32_t size) const {
    if (address == ev1wl::kEditorCommunicationLevelAddress) return {1};
    if (address == ev1wl::kEditorCommunicationRevisionAddress) return {1};
    if (address == ev1wl::kVersionAddress) return {1, 10, 2};
    if (address == ev1wl::kBatteryAddress) return {75};
    for (const std::string_view block : ev1wl::allBlocks()) {
      for (const auto& parameter : ev1wl::parametersForBlock(block)) {
        const auto parameter_address = ev1wl::blockAddress(block, parameter);
        if (address == parameter_address && size == 1) {
          return {static_cast<std::uint8_t>(
              values_.at(std::string(block)).at(parameter.key))};
        }
      }
      const std::uint32_t base = block == "Total"
                                     ? ev1wl::kTotalBase
                                     : ev1wl::midiBlocks().at(std::string(block)).base;
      const auto& definitions = ev1wl::parametersForBlock(block);
      if (address == base && size == definitions.size()) {
        Bytes data(definitions.size());
        for (const auto& parameter : definitions) {
          data.at(static_cast<std::size_t>(parameter.offset)) =
              static_cast<std::uint8_t>(
                  values_.at(std::string(block)).at(parameter.key));
        }
        return data;
      }
    }
    throw std::invalid_argument("recorded transcript has no address");
  }

  void write(std::uint32_t address, std::uint8_t value) {
    for (const std::string_view block : ev1wl::allBlocks()) {
      for (const auto& parameter : ev1wl::parametersForBlock(block)) {
        if (ev1wl::blockAddress(block, parameter) == address) {
          values_.at(std::string(block)).at(parameter.key) = value;
          return;
        }
      }
    }
    throw std::invalid_argument("recorded transcript rejected write address");
  }

  bool open_ = false;
  bool cancelled_ = false;
  bool editor_mode_ = false;
  ev1wl::ConfigValues values_;
  std::deque<Bytes> received_;
  std::vector<Bytes> sent_;
};

void protocolChecks() {
  EV1WL_CHECK(ev1wl::rolandChecksum({0x10, 0x00, 0x00, 0x00, 0x00}) ==
               0x70);
  const Bytes expected_rq1 = {0xF0, 0x41, 0x10, 0x00, 0x00, 0x00, 0x00,
                              0x10, 0x11, 0x7F, 0x01, 0x00, 0x01, 0x00,
                              0x00, 0x00, 0x03, 0x7C, 0xF7};
  EV1WL_CHECK(ev1wl::buildRq1(ev1wl::kVersionAddress, 3) == expected_rq1);

  const Bytes data = {0x05, 0x00, 0x04};
  const auto parsed =
      ev1wl::parseDt1(ev1wl::buildDt1(ev1wl::kTotalBase + 1, data));
  EV1WL_CHECK(parsed.address == ev1wl::kTotalBase + 1);
  EV1WL_CHECK(parsed.data == data);

  Bytes bad = ev1wl::buildDt1(ev1wl::kTotalBase, {1});
  bad.at(bad.size() - 2) ^= 1;
  EV1WL_CHECK_THROWS(std::invalid_argument, ev1wl::parseDt1(bad));
  EV1WL_CHECK_THROWS(std::invalid_argument,
                     ev1wl::buildRq1(0x80000000U, 1));
  EV1WL_CHECK_THROWS(std::invalid_argument,
                     ev1wl::buildDt1(ev1wl::kTotalBase, {}));
}

void parameterChecks() {
  const auto values = ev1wl::defaults();
  EV1WL_CHECK(ev1wl::validateConfigValues(values).ok());
  auto incomplete = values;
  incomplete.at("USB").erase("exp_off_cc");
  EV1WL_CHECK(!ev1wl::validateConfigValues(incomplete).ok());
  auto invalid = values;
  invalid.at("Total").at("exp_curve") = 99;
  EV1WL_CHECK(!ev1wl::validateConfigValues(invalid).ok());
  auto wrong_key = values;
  auto entry = wrong_key.at("USB").extract("exp_off_cc");
  entry.key() = "unknown";
  wrong_key.at("USB").insert(std::move(entry));
  EV1WL_CHECK(!ev1wl::validateConfigValues(wrong_key).ok());
  auto wrong_block = values;
  auto block = wrong_block.extract("USB");
  block.key() = "unknown";
  wrong_block.insert(std::move(block));
  EV1WL_CHECK(!ev1wl::validateConfigValues(wrong_block).ok());
}

void sessionChecks() {
  RecordedTransport transport;
  ev1wl::Session session(transport);
  const ev1wl::HandshakeResult handshake = session.handshake();
  EV1WL_CHECK(handshake.status.ok());
  EV1WL_CHECK(handshake.value.has_value());
  EV1WL_CHECK(handshake.value->communication_level == 1);
  EV1WL_CHECK(!transport.editorMode());

  const ev1wl::SnapshotResult snapshot = session.readSnapshot();
  EV1WL_CHECK(snapshot.status.ok());
  EV1WL_CHECK(snapshot.value.has_value());
  EV1WL_CHECK(snapshot.value->version == "1.10.2");
  EV1WL_CHECK(snapshot.value->battery == 75);
  EV1WL_CHECK(!transport.editorMode());

  auto desired = snapshot.value->values;
  desired.at("USB").at("exp_off_cc") = 11;
  const ev1wl::WriteResult write = session.writeDiff(desired);
  EV1WL_CHECK(write.status.ok());
  EV1WL_CHECK(write.applied.size() == 1);
  EV1WL_CHECK(transport.values().at("USB").at("exp_off_cc") == 11);
  EV1WL_CHECK(write.verified_snapshot->values.at("USB").at("exp_off_cc") == 11);
  EV1WL_CHECK(!transport.editorMode());
}

}  // namespace

int main() {
  protocolChecks();
  parameterChecks();
  sessionChecks();
  return ev1wl_test::finish();
}
