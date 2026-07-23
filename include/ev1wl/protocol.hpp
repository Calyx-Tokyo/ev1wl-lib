#pragma once

#include "ev1wl/constants.hpp"
#include "ev1wl/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace ev1wl {

using Bytes = std::vector<std::uint8_t>;

[[nodiscard]] std::uint8_t rolandChecksum(const Bytes& address_and_data);

[[nodiscard]] Bytes buildRq1(std::uint32_t address, std::uint32_t size,
                             std::uint8_t device_id = kDeviceId);

[[nodiscard]] Bytes buildDt1(std::uint32_t address, const Bytes& data,
                             std::uint8_t device_id = kDeviceId);

[[nodiscard]] ParsedDt1 parseDt1(const Bytes& message);

[[nodiscard]] std::string formatVersion(const Bytes& data,
                                        bool include_revision = false);

}  // namespace ev1wl
