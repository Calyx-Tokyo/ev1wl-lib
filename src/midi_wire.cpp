#include "ev1wl/midi_wire.hpp"

#include <cstddef>
#include <optional>

namespace ev1wl {

std::vector<Bytes> extractMidiMessagesFromWireBuffer(const Bytes& data) {
  if (data.empty()) {
    return {};
  }

  std::vector<Bytes> messages;
  std::size_t i = 0;
  const std::size_t n = data.size();

  while (i < n) {
    const std::uint8_t b = data[i];

    if (b == 0xF0) {
      const std::size_t start = i;
      ++i;
      while (i < n && data[i] != 0xF7) {
        ++i;
      }
      if (i < n) {
        ++i;
      }
      messages.emplace_back(data.begin() + static_cast<std::ptrdiff_t>(start),
                            data.begin() + static_cast<std::ptrdiff_t>(i));
      continue;
    }

    if (b >= 0xF8) {
      messages.push_back({data[i]});
      ++i;
      continue;
    }

    if (b < 0x80) {
      ++i;
      continue;
    }

    const std::uint8_t status = b;
    const std::uint8_t hi = static_cast<std::uint8_t>(status & 0xF0);
    if (hi == 0x80 || hi == 0x90 || hi == 0xA0 || hi == 0xB0 || hi == 0xE0) {
      if (i + 3 <= n && data[i + 1] < 0x80 && data[i + 2] < 0x80) {
        messages.emplace_back(data.begin() + static_cast<std::ptrdiff_t>(i),
                              data.begin() + static_cast<std::ptrdiff_t>(i + 3));
        i += 3;
        continue;
      }
    } else if (hi == 0xC0 || hi == 0xD0) {
      if (i + 2 <= n && data[i + 1] < 0x80) {
        messages.emplace_back(data.begin() + static_cast<std::ptrdiff_t>(i),
                              data.begin() + static_cast<std::ptrdiff_t>(i + 2));
        i += 2;
        continue;
      }
    }

    ++i;
  }

  return messages;
}

std::vector<Bytes> BleMidiSysexDecoder::feed(const Bytes& packet) {
  if (packet.empty()) {
    return {};
  }

  Bytes data;
  if ((packet[0] & 0x80) != 0) {
    data.assign(packet.begin() + 1, packet.end());
  } else {
    data = packet;
  }

  Bytes midi;
  midi.reserve(data.size());
  for (std::size_t index = 0; index < data.size(); ++index) {
    const std::uint8_t byte = data[index];
    const std::optional<std::uint8_t> next_byte =
        (index + 1 < data.size())
            ? std::optional<std::uint8_t>{data[index + 1]}
            : std::nullopt;
    if ((byte & 0x80) != 0 && next_byte.has_value() &&
        (*next_byte == 0xF0 || *next_byte == 0xF7)) {
      continue;
    }
    midi.push_back(byte);
  }

  std::vector<Bytes> messages;
  for (std::uint8_t byte : midi) {
    if (byte == 0xF0) {
      buffer_ = {byte};
      in_sysex_ = true;
    } else if (in_sysex_) {
      buffer_.push_back(byte);
      if (byte == 0xF7) {
        messages.push_back(buffer_);
        buffer_.clear();
        in_sysex_ = false;
      }
    }
  }
  return messages;
}

}  // namespace ev1wl
