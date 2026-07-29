#include "ev1wl/protocol.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace ev1wl {
namespace {

Bytes sevenBitQuad(std::uint32_t value, const char* field) {
  Bytes bytes{
      static_cast<std::uint8_t>((value >> 24) & 0xFF),
      static_cast<std::uint8_t>((value >> 16) & 0xFF),
      static_cast<std::uint8_t>((value >> 8) & 0xFF),
      static_cast<std::uint8_t>(value & 0xFF),
  };
  if (std::any_of(bytes.begin(), bytes.end(),
                  [](std::uint8_t byte) { return byte > 0x7F; })) {
    throw std::invalid_argument(std::string(field) +
                                " contains a non-seven-bit byte");
  }
  return bytes;
}

Bytes addrBytes(std::uint32_t value) { return sevenBitQuad(value, "address"); }

Bytes sizeBytes(std::uint32_t value) { return sevenBitQuad(value, "size"); }

}  // namespace

std::uint8_t rolandChecksum(const Bytes& address_and_data) {
  unsigned sum = 0;
  for (std::uint8_t b : address_and_data) {
    sum += b;
  }
  return static_cast<std::uint8_t>((128 - (sum & 0x7F)) & 0x7F);
}

Bytes buildRq1(std::uint32_t address, std::uint32_t size,
               std::uint8_t device_id) {
  if (device_id > 0x7F) {
    throw std::invalid_argument("device id must be seven-bit");
  }
  if (size == 0) {
    throw std::invalid_argument("RQ1 size must be non-zero");
  }
  Bytes body;
  body.reserve(2 + kModelId.size() + 1 + 8);
  body.push_back(kRolandId);
  body.push_back(device_id);
  body.insert(body.end(), kModelId.begin(), kModelId.end());
  body.push_back(kRq1);
  const Bytes a = addrBytes(address);
  const Bytes s = sizeBytes(size);
  body.insert(body.end(), a.begin(), a.end());
  body.insert(body.end(), s.begin(), s.end());

  Bytes out;
  out.reserve(body.size() + 3);
  out.push_back(0xF0);
  out.insert(out.end(), body.begin(), body.end());
  // checksum over body[8:] (address + size), matching Python body[8:]
  out.push_back(rolandChecksum(Bytes(body.begin() + 8, body.end())));
  out.push_back(0xF7);
  return out;
}

Bytes buildDt1(std::uint32_t address, const Bytes& data,
               std::uint8_t device_id) {
  if (device_id > 0x7F) {
    throw std::invalid_argument("device id must be seven-bit");
  }
  if (data.empty()) {
    throw std::invalid_argument("DT1 data must not be empty");
  }
  for (std::uint8_t byte : data) {
    if (byte > 0x7F) {
      throw std::invalid_argument("EV-1-WL parameter DT1 data must be 7-bit");
    }
  }

  Bytes body;
  body.reserve(2 + kModelId.size() + 1 + 4 + data.size());
  body.push_back(kRolandId);
  body.push_back(device_id);
  body.insert(body.end(), kModelId.begin(), kModelId.end());
  body.push_back(kDt1);
  const Bytes a = addrBytes(address);
  body.insert(body.end(), a.begin(), a.end());
  body.insert(body.end(), data.begin(), data.end());

  Bytes out;
  out.reserve(body.size() + 3);
  out.push_back(0xF0);
  out.insert(out.end(), body.begin(), body.end());
  out.push_back(rolandChecksum(Bytes(body.begin() + 8, body.end())));
  out.push_back(0xF7);
  return out;
}

ParsedDt1 parseDt1(const Bytes& message) {
  if (message.size() < 15 || message.front() != 0xF0 || message.back() != 0xF7) {
    throw std::invalid_argument("not a complete SysEx message");
  }
  const Bytes payload(message.begin() + 1, message.end() - 1);
  if (payload.empty() || payload[0] != kRolandId) {
    throw std::invalid_argument("not a Roland SysEx message");
  }
  if (payload.size() < 13) {
    throw std::invalid_argument("not a complete SysEx message");
  }
  if (!std::equal(kModelId.begin(), kModelId.end(), payload.begin() + 2)) {
    throw std::invalid_argument("unexpected model id");
  }
  if (payload[7] != kDt1) {
    throw std::invalid_argument("not a DT1 message");
  }
  const Bytes checksum_region(payload.begin() + 8, payload.end() - 1);
  if (rolandChecksum(checksum_region) != payload.back()) {
    throw std::invalid_argument("bad Roland checksum");
  }
  const std::uint32_t address =
      (static_cast<std::uint32_t>(payload[8]) << 24) |
      (static_cast<std::uint32_t>(payload[9]) << 16) |
      (static_cast<std::uint32_t>(payload[10]) << 8) |
      static_cast<std::uint32_t>(payload[11]);
  if (payload[1] > 0x7F ||
      std::any_of(payload.begin() + 8, payload.end() - 1,
                  [](std::uint8_t byte) { return byte > 0x7F; })) {
    throw std::invalid_argument("DT1 contains a non-seven-bit field");
  }
  Bytes data(payload.begin() + 12, payload.end() - 1);
  return ParsedDt1{payload[1], address, std::move(data)};
}

std::string formatVersion(const Bytes& data, bool include_revision) {
  if (data.size() < 3) {
    if (data.empty()) {
      return "-";
    }
    std::ostringstream oss;
    for (std::size_t i = 0; i < data.size(); ++i) {
      if (i != 0) {
        oss << ' ';
      }
      oss << std::hex << std::setfill('0') << std::setw(2)
          << static_cast<unsigned>(data[i]);
    }
    return oss.str();
  }
  std::ostringstream oss;
  oss << static_cast<int>(data[0]) << '.' << std::setfill('0') << std::setw(2)
      << static_cast<int>(data[1]);
  if (include_revision) {
    oss << '.' << static_cast<int>(data[2]);
  }
  return oss.str();
}

}  // namespace ev1wl
