#pragma once

#include <cstdint>
#include <vector>

namespace ev1wl {

using Bytes = std::vector<std::uint8_t>;

/// Split raw BLE-notification or USB-MIDI bytes into discrete MIDI messages.
[[nodiscard]] std::vector<Bytes> extractMidiMessagesFromWireBuffer(
    const Bytes& data);

/// Reassemble BLE MIDI SysEx fragmented across packets (timestamp stripping).
class BleMidiSysexDecoder {
 public:
  [[nodiscard]] std::vector<Bytes> feed(const Bytes& packet);

 private:
  Bytes buffer_;
  bool in_sysex_ = false;
};

}  // namespace ev1wl
