#include "ev1wl/midi_wire.hpp"

#include <algorithm>
#include <stdexcept>

namespace ev1wl {
namespace {

Bytes bleTimestamp(std::uint16_t timestamp_ms) {
  const std::uint16_t timestamp = timestamp_ms & 0x1FFFU;
  return {static_cast<std::uint8_t>(0x80U | ((timestamp >> 7U) & 0x3FU)),
          static_cast<std::uint8_t>(0x80U | (timestamp & 0x7FU))};
}

}  // namespace

MidiStreamDecoder::MidiStreamDecoder(std::size_t maximum_message_size)
    : maximum_message_size_(maximum_message_size) {
  if (maximum_message_size_ < 3) {
    throw std::invalid_argument("maximum MIDI message size must be at least 3");
  }
}

int MidiStreamDecoder::dataLength(std::uint8_t status) noexcept {
  if (status >= 0x80 && status <= 0xEF) {
    const std::uint8_t family = status & 0xF0U;
    return family == 0xC0 || family == 0xD0 ? 1 : 2;
  }
  switch (status) {
    case 0xF1:
    case 0xF3:
      return 1;
    case 0xF2:
      return 2;
    case 0xF6:
    case 0xF8:
    case 0xF9:
    case 0xFA:
    case 0xFB:
    case 0xFC:
    case 0xFD:
    case 0xFE:
    case 0xFF:
      return 0;
    default:
      return -1;
  }
}

bool MidiStreamDecoder::looksLikeCompleteStatus(const Bytes& bytes,
                                                std::size_t offset) const noexcept {
  if (offset >= bytes.size()) {
    return false;
  }
  const std::uint8_t status = bytes[offset];
  if (status == 0xF0 || status == 0xF7) {
    return true;
  }
  const int length = dataLength(status);
  if (length < 0 || offset + 1U + static_cast<std::size_t>(length) > bytes.size()) {
    return false;
  }
  for (int index = 0; index < length; ++index) {
    if ((bytes[offset + 1U + static_cast<std::size_t>(index)] & 0x80U) != 0) {
      return false;
    }
  }
  return true;
}

void MidiStreamDecoder::processByte(std::uint8_t byte,
                                    std::vector<Bytes>& messages) {
  if (byte >= 0xF8) {
    messages.push_back({byte});
    return;
  }

  if (in_sysex_) {
    if (byte == 0xF7) {
      sysex_.push_back(byte);
      messages.push_back(sysex_);
      sysex_.clear();
      in_sysex_ = false;
      return;
    }
    if ((byte & 0x80U) != 0) {
      sysex_.clear();
      in_sysex_ = false;
      throw std::invalid_argument("unexpected status inside SysEx stream");
    }
    if (sysex_.size() >= maximum_message_size_) {
      sysex_.clear();
      in_sysex_ = false;
      throw std::length_error("SysEx message exceeds configured limit");
    }
    sysex_.push_back(byte);
    return;
  }

  if ((byte & 0x80U) != 0) {
    if (byte == 0xF0) {
      sysex_ = {byte};
      in_sysex_ = true;
      current_.clear();
      expected_data_ = 0;
      running_status_ = 0;
      return;
    }
    const int length = dataLength(byte);
    if (length < 0) {
      throw std::invalid_argument("unsupported or stray MIDI status byte");
    }
    current_ = {byte};
    expected_data_ = length;
    if (byte < 0xF0) {
      running_status_ = byte;
    } else {
      running_status_ = 0;
    }
    if (expected_data_ == 0) {
      messages.push_back(current_);
      current_.clear();
    }
    return;
  }

  if (expected_data_ == 0) {
    if (running_status_ == 0) {
      throw std::invalid_argument("MIDI data byte without status");
    }
    current_ = {running_status_};
    expected_data_ = dataLength(running_status_);
  }
  current_.push_back(byte);
  --expected_data_;
  if (expected_data_ == 0) {
    messages.push_back(current_);
    current_.clear();
  }
}

std::vector<Bytes> MidiStreamDecoder::feedUsb(const Bytes& bytes) {
  std::vector<Bytes> messages;
  for (const std::uint8_t byte : bytes) {
    processByte(byte, messages);
  }
  return messages;
}

std::vector<Bytes> MidiStreamDecoder::feedBle(const Bytes& packet) {
  if (packet.size() < 2 || (packet.front() & 0x80U) == 0) {
    throw std::invalid_argument("BLE-MIDI packet is missing its header");
  }

  std::vector<Bytes> messages;
  bool timestamp_expected = true;
  for (std::size_t index = 1; index < packet.size(); ++index) {
    const std::uint8_t byte = packet[index];
    if (in_sysex_) {
      if (byte == 0xF7) {
        processByte(byte, messages);
        timestamp_expected = true;
      } else if ((byte & 0x80U) != 0) {
        // SysEx payload is seven-bit. Any other high-bit byte in a BLE-MIDI
        // SysEx fragment is a timestamp and must not reach the MIDI parser.
        continue;
      } else {
        processByte(byte, messages);
      }
      continue;
    }

    if (timestamp_expected && (byte & 0x80U) != 0 &&
        !looksLikeCompleteStatus(packet, index)) {
      timestamp_expected = false;
      continue;
    }

    const std::size_t before = messages.size();
    processByte(byte, messages);
    if (messages.size() != before) {
      timestamp_expected = true;
    } else if (byte == 0xF0 || expected_data_ > 0) {
      timestamp_expected = false;
    }
  }
  return messages;
}

void MidiStreamDecoder::reset() noexcept {
  current_.clear();
  sysex_.clear();
  running_status_ = 0;
  expected_data_ = 0;
  in_sysex_ = false;
}

std::vector<Bytes> extractMidiMessagesFromWireBuffer(const Bytes& data) {
  if (data.empty()) {
    return {};
  }
  MidiStreamDecoder decoder;
  if (data.size() >= 2 && data.front() != 0xF0 &&
      (data.front() & 0x80U) != 0 && (data[1] & 0x80U) != 0) {
    return decoder.feedBle(data);
  }
  return decoder.feedUsb(data);
}

std::vector<Bytes> buildBleMidiPackets(const Bytes& midi_message,
                                       std::uint16_t timestamp_ms,
                                       std::size_t maximum_packet_size) {
  if (midi_message.empty()) {
    throw std::invalid_argument("MIDI message must not be empty");
  }
  if (maximum_packet_size < 3) {
    throw std::invalid_argument("BLE-MIDI packet size must be at least 3");
  }
  if (midi_message.size() > kDefaultMaximumMidiMessageSize) {
    throw std::length_error("MIDI message exceeds BLE encoder limit");
  }
  const Bytes timestamp = bleTimestamp(timestamp_ms);
  const std::uint8_t header = timestamp.front();
  const std::uint8_t low = timestamp.back();

  if (midi_message.front() == 0xF0) {
    if (midi_message.back() != 0xF7) {
      throw std::invalid_argument("SysEx message must terminate with F7");
    }
    const std::size_t body_size = midi_message.size() - 1;
    std::vector<Bytes> packets;
    std::size_t offset = 0;
    while (offset < body_size) {
      Bytes packet{header};
      if (offset == 0) {
        packet.push_back(low);
      }
      const std::size_t available = maximum_packet_size - packet.size();
      const bool final_packet =
          available >= 2 && body_size - offset <= available - 2;
      const std::size_t reserved_tail = final_packet ? 2U : 0U;
      const std::size_t capacity = maximum_packet_size - packet.size() - reserved_tail;
      const std::size_t take = std::min(capacity, body_size - offset);
      if (take == 0) {
        throw std::invalid_argument("BLE-MIDI packet size cannot encode SysEx");
      }
      packet.insert(packet.end(), midi_message.begin() +
                                      static_cast<std::ptrdiff_t>(offset),
                    midi_message.begin() +
                        static_cast<std::ptrdiff_t>(offset + take));
      offset += take;
      if (offset == body_size) {
        packet.push_back(low);
        packet.push_back(0xF7);
      }
      packets.push_back(std::move(packet));
    }
    return packets;
  }

  if (midi_message.front() < 0x80) {
    throw std::invalid_argument("MIDI message must begin with a status byte");
  }
  const std::size_t payload_capacity = maximum_packet_size - timestamp.size();
  std::vector<Bytes> packets;
  for (std::size_t offset = 0; offset < midi_message.size();
       offset += payload_capacity) {
    Bytes packet = timestamp;
    const std::size_t take =
        std::min(payload_capacity, midi_message.size() - offset);
    packet.insert(packet.end(),
                  midi_message.begin() + static_cast<std::ptrdiff_t>(offset),
                  midi_message.begin() +
                      static_cast<std::ptrdiff_t>(offset + take));
    packets.push_back(std::move(packet));
  }
  return packets;
}

std::vector<Bytes> BleMidiSysexDecoder::feed(const Bytes& packet) {
  std::vector<Bytes> sysex_messages;
  for (Bytes& message : decoder_.feedBle(packet)) {
    if (!message.empty() && message.front() == 0xF0) {
      sysex_messages.push_back(std::move(message));
    }
  }
  return sysex_messages;
}

}  // namespace ev1wl
