#include "ev1wl/midi_wire.hpp"

#include "test_support.hpp"

#include <stdexcept>

int main() {
  using ev1wl::Bytes;

  EV1WL_CHECK((ev1wl::extractMidiMessagesFromWireBuffer({0xB0, 11, 64}) ==
                std::vector<Bytes>{{0xB0, 11, 64}}));
  EV1WL_CHECK(
      ev1wl::extractMidiMessagesFromWireBuffer({0x81, 0x82, 0xB0, 1, 2,
                                                0xB0, 3, 4}) ==
      (std::vector<Bytes>{{0xB0, 1, 2}, {0xB0, 3, 4}}));

  ev1wl::MidiStreamDecoder usb;
  EV1WL_CHECK(usb.feedUsb({0xB0, 1}).empty());
  EV1WL_CHECK(usb.feedUsb({2, 3, 4}) ==
               (std::vector<Bytes>{{0xB0, 1, 2}, {0xB0, 3, 4}}));

  ev1wl::MidiStreamDecoder ble;
  EV1WL_CHECK(ble.feedBle({0x80, 0x80, 0xF0, 0x41, 0x10}).empty());
  EV1WL_CHECK(ble.feedBle({0x80, 0x41, 0x80, 0xF7}) ==
               (std::vector<Bytes>{{0xF0, 0x41, 0x10, 0x41, 0xF7}}));

  const Bytes sysex = {0xF0, 0x41, 0x10, 0x00, 0x00, 0x00,
                       0x00, 0x10, 0x12, 0x10, 0x00, 0x00,
                       0x00, 0x01, 0x6F, 0xF7};
  const auto packets = ev1wl::buildBleMidiPackets(sysex, 0x1234, 8);
  ev1wl::BleMidiSysexDecoder round_trip;
  std::vector<Bytes> decoded;
  for (const auto& packet : packets) {
    auto messages = round_trip.feed(packet);
    decoded.insert(decoded.end(), messages.begin(), messages.end());
  }
  EV1WL_CHECK((decoded == std::vector<Bytes>{sysex}));

  EV1WL_CHECK_THROWS(std::invalid_argument, ble.feedBle({0x01, 0x02}));
  EV1WL_CHECK_THROWS(std::invalid_argument,
                     ev1wl::buildBleMidiPackets({0xF0, 0x01}, 0));
  return ev1wl_test::finish();
}
