#pragma once

#include <cstdint>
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

class SmfParseError : public std::invalid_argument {
 public:
  using std::invalid_argument::invalid_argument;
};

class UpdateValidationError : public std::invalid_argument {
 public:
  using std::invalid_argument::invalid_argument;
};

}  // namespace ev1wl
