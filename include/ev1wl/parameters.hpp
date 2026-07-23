#pragma once

#include "ev1wl/types.hpp"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ev1wl {

[[nodiscard]] const std::vector<Parameter>& totalParameters();
[[nodiscard]] const std::vector<Parameter>& midiParameters();
[[nodiscard]] const std::map<std::string, MidiBlock>& midiBlocks();

[[nodiscard]] const std::vector<std::string_view>& colorLabels();
[[nodiscard]] const std::vector<std::string_view>& colorLabelsJa();
[[nodiscard]] const std::vector<std::string_view>& modeLabels();
[[nodiscard]] const std::vector<std::string_view>& modeLabelsJa();
[[nodiscard]] const std::vector<std::string_view>& curveLabels();
[[nodiscard]] const std::vector<std::string_view>& curveLabelsJa();
[[nodiscard]] const std::vector<std::string_view>& allBlocks();

/// Nested map: block key -> (parameter key -> value).
[[nodiscard]] std::map<std::string, std::map<std::string, int>> defaults();

[[nodiscard]] int clampParameter(const Parameter& param, int value);

[[nodiscard]] std::uint32_t blockAddress(std::string_view block_key,
                                         const Parameter& param);

[[nodiscard]] const std::vector<Parameter>& parametersForBlock(
    std::string_view block_key);

}  // namespace ev1wl
