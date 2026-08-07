#pragma once

#include "ev1wl/protocol.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ev1wl {

inline constexpr std::size_t kDefaultMaximumMidiMessageSize = 64U * 1024U;

/// Stateful MIDI 1.0 stream parser with running-status and fragmented SysEx
/// support. BLE input additionally validates/strips the BLE-MIDI header and
/// timestamp bytes.
class MidiStreamDecoder {
 public:
  explicit MidiStreamDecoder(
      std::size_t maximum_message_size = kDefaultMaximumMidiMessageSize);

  [[nodiscard]] std::vector<Bytes> feedUsb(const Bytes& bytes);
  [[nodiscard]] std::vector<Bytes> feedBle(const Bytes& packet);
  void reset() noexcept;

 private:
  void processByte(std::uint8_t byte, std::vector<Bytes>& messages);
  [[nodiscard]] static int dataLength(std::uint8_t status) noexcept;
  [[nodiscard]] bool looksLikeCompleteStatus(const Bytes& bytes,
                                             std::size_t offset) const noexcept;

  std::size_t maximum_message_size_;
  Bytes current_;
  Bytes sysex_;
  std::uint8_t running_status_ = 0;
  int expected_data_ = 0;
  bool in_sysex_ = false;
};

/// Convenience parser for one complete USB message or BLE notification. For
/// fragmented streams retain a MidiStreamDecoder instance instead.
[[nodiscard]] std::vector<Bytes> extractMidiMessagesFromWireBuffer(
    const Bytes& data);

/// Encode one complete MIDI message as BLE-MIDI packets. SysEx is fragmented
/// without splitting its terminating F7 timestamp pair.
[[nodiscard]] std::vector<Bytes> buildBleMidiPackets(
    const Bytes& midi_message, std::uint16_t timestamp_ms,
    std::size_t maximum_packet_size = 20);

/// Backward-compatible narrow decoder that only returns completed SysEx.
class BleMidiSysexDecoder {
 public:
  explicit BleMidiSysexDecoder(
      std::size_t maximum_message_size = kDefaultMaximumMidiMessageSize)
      : decoder_(maximum_message_size) {}

  [[nodiscard]] std::vector<Bytes> feed(const Bytes& packet);
  void reset() noexcept { decoder_.reset(); }

 private:
  MidiStreamDecoder decoder_;
};

}  // namespace ev1wl
