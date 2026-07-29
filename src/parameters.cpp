#include "ev1wl/parameters.hpp"

#include "ev1wl/constants.hpp"

#include <algorithm>
#include <stdexcept>

namespace ev1wl {
namespace {

const std::vector<Parameter>& totalParamsStorage() {
  static const std::vector<Parameter> params = {
      {"midi_tx_channel", "MIDI Tx Channel", 0, 0, 15, 0},
      {"exp_sw_led_color", "EXP SW LED Color", 1, 0, 6, 5},
      {"exp_curve", "EXP Curve", 2, 0, 4, 0},
      {"exp_sw_sens", "EXP SW Sens", 3, 0, 15, 8},
      {"exp_sw_state", "EXP SW State", 4, 0, 1, 0},
      {"exp_sw_mode", "EXP SW Mode", 5, 0, 1, 0},
      {"ctl1_mode", "CTL1 Mode", 6, 0, 1, 0},
      {"ctl2_mode", "CTL2 Mode", 7, 0, 1, 0},
  };
  return params;
}

const std::vector<Parameter>& midiParamsStorage() {
  static const std::vector<Parameter> params = {
      {"exp_off_cc", "EXP Off CC#", 0x00, 0, 127, 0},
      {"exp_off_min", "EXP Off Range Min", 0x01, 0, 127, 0},
      {"exp_off_max", "EXP Off Range Max", 0x02, 0, 127, 127},
      {"exp_on_cc", "EXP On CC#", 0x03, 0, 127, 0},
      {"exp_on_min", "EXP On Range Min", 0x04, 0, 127, 0},
      {"exp_on_max", "EXP On Range Max", 0x05, 0, 127, 127},
      {"exp_sw_cc", "EXP SW CC#", 0x06, 0, 127, 0},
      {"exp_sw_off", "EXP SW Off Value", 0x07, 0, 126, 0},
      {"exp_sw_on", "EXP SW On Value", 0x08, 1, 127, 127},
      {"ctl1_cc", "CTL1 CC#", 0x09, 0, 127, 0},
      {"ctl1_off", "CTL1 Off Value", 0x0A, 0, 126, 0},
      {"ctl1_on", "CTL1 On Value", 0x0B, 1, 127, 127},
      {"ctl2_cc", "CTL2 CC#", 0x0C, 0, 127, 0},
      {"ctl2_off", "CTL2 Off Value", 0x0D, 0, 126, 0},
      {"ctl2_on", "CTL2 On Value", 0x0E, 1, 127, 127},
      {"exp_off_enabled", "EXP Off CC Enable", 0x0F, 0, 1, 0},
      {"exp_on_enabled", "EXP On CC Enable", 0x10, 0, 1, 0},
      {"exp_sw_enabled", "EXP SW CC Enable", 0x11, 0, 1, 0},
      {"ctl1_enabled", "CTL1 CC Enable", 0x12, 0, 1, 0},
      {"ctl2_enabled", "CTL2 CC Enable", 0x13, 0, 1, 0},
  };
  return params;
}

}  // namespace

const std::vector<Parameter>& totalParameters() { return totalParamsStorage(); }

const std::vector<Parameter>& midiParameters() { return midiParamsStorage(); }

const std::map<std::string, MidiBlock>& midiBlocks() {
  static const std::map<std::string, MidiBlock> blocks = {
      {"Bluetooth", {"Bluetooth", "Bluetooth", kBluetoothBase}},
      {"USB", {"USB", "USB", kUsbBase}},
      {"MIDI OUT", {"MIDI OUT", "MIDI OUT", kMidiOutBase}},
  };
  return blocks;
}

const std::vector<std::string_view>& colorLabels() {
  static const std::vector<std::string_view> labels = {
      "RED", "BLUE", "LIGHT BLUE", "GREEN", "YELLOW", "WHITE", "PURPLE"};
  return labels;
}

const std::vector<std::string_view>& colorLabelsJa() {
  static const std::vector<std::string_view> labels = {
      "レッド", "ブルー", "ライトブルー", "グリーン",
      "イエロー", "ホワイト", "パープル"};
  return labels;
}

const std::vector<std::string_view>& modeLabels() {
  static const std::vector<std::string_view> labels = {"LATCH", "MOMENTARY"};
  return labels;
}

const std::vector<std::string_view>& modeLabelsJa() {
  static const std::vector<std::string_view> labels = {"ラッチ", "モーメンタリー"};
  return labels;
}

const std::vector<std::string_view>& curveLabels() {
  static const std::vector<std::string_view> labels = {
      "NORMAL", "SLOW1", "SLOW2", "FAST", "CURVE4"};
  return labels;
}

const std::vector<std::string_view>& curveLabelsJa() {
  static const std::vector<std::string_view> labels = {
      "ノーマル", "スロー1", "スロー2", "ファスト", "カーブ4"};
  return labels;
}

const std::vector<std::string_view>& allBlocks() {
  static const std::vector<std::string_view> blocks = {
      "Total", "Bluetooth", "USB", "MIDI OUT"};
  return blocks;
}

std::map<std::string, std::map<std::string, int>> defaults() {
  std::map<std::string, std::map<std::string, int>> result;
  std::map<std::string, int> total;
  for (const auto& param : totalParameters()) {
    total[param.key] = param.initial;
  }
  result["Total"] = std::move(total);

  for (const auto& [block_key, _] : midiBlocks()) {
    std::map<std::string, int> block;
    for (const auto& param : midiParameters()) {
      block[param.key] = param.initial;
    }
    result[block_key] = std::move(block);
  }
  return result;
}

int clampParameter(const Parameter& param, int value) {
  return std::max(param.minimum, std::min(param.maximum, value));
}

std::uint32_t blockAddress(std::string_view block_key, const Parameter& param) {
  if (block_key == "Total") {
    return kTotalBase + static_cast<std::uint32_t>(param.offset);
  }
  const auto& blocks = midiBlocks();
  const auto it = blocks.find(std::string(block_key));
  if (it == blocks.end()) {
    throw std::invalid_argument("unknown MIDI block: " + std::string(block_key));
  }
  return it->second.base + static_cast<std::uint32_t>(param.offset);
}

const std::vector<Parameter>& parametersForBlock(std::string_view block_key) {
  if (block_key == "Total") {
    return totalParameters();
  }
  if (midiBlocks().find(std::string(block_key)) == midiBlocks().end()) {
    throw std::invalid_argument("unknown MIDI block: " + std::string(block_key));
  }
  return midiParameters();
}

const Parameter* findParameter(std::string_view block_key,
                               std::string_view parameter_key) {
  try {
    const auto& parameters = parametersForBlock(block_key);
    const auto found = std::find_if(
        parameters.begin(), parameters.end(), [parameter_key](const Parameter& parameter) {
          return parameter.key == parameter_key;
        });
    return found == parameters.end() ? nullptr : &*found;
  } catch (const std::invalid_argument&) {
    return nullptr;
  }
}

Status validateConfigValues(const ConfigValues& values) {
  if (values.size() != allBlocks().size()) {
    return Status::failure(ErrorCode::invalid_argument,
                           "configuration must contain every EV-1-WL block");
  }
  for (const std::string_view block : allBlocks()) {
    const auto block_it = values.find(std::string(block));
    if (block_it == values.end()) {
      return Status::failure(ErrorCode::invalid_argument,
                             "missing configuration block: " + std::string(block));
    }
    const auto& definitions = parametersForBlock(block);
    if (block_it->second.size() != definitions.size()) {
      return Status::failure(ErrorCode::invalid_argument,
                             "configuration block is incomplete: " +
                                 std::string(block));
    }
    for (const auto& definition : definitions) {
      const auto value_it = block_it->second.find(definition.key);
      if (value_it == block_it->second.end()) {
        return Status::failure(ErrorCode::invalid_argument,
                               "missing parameter: " + std::string(block) + "/" +
                                   definition.key);
      }
      if (value_it->second < definition.minimum ||
          value_it->second > definition.maximum) {
        return Status::failure(ErrorCode::invalid_argument,
                               "parameter out of range: " + std::string(block) + "/" +
                                   definition.key);
      }
    }
    for (const auto& [key, value] : block_it->second) {
      (void)value;
      if (findParameter(block, key) == nullptr) {
        return Status::failure(ErrorCode::invalid_argument,
                               "unknown parameter: " + std::string(block) + "/" + key);
      }
    }
  }
  for (const auto& [block, parameters] : values) {
    (void)parameters;
    if (std::find(allBlocks().begin(), allBlocks().end(), block) ==
        allBlocks().end()) {
      return Status::failure(ErrorCode::invalid_argument,
                             "unknown configuration block: " + block);
    }
  }
  return Status::success();
}

}  // namespace ev1wl
