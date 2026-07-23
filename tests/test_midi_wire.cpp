#include "ev1wl/midi_wire.hpp"

#include <gtest/gtest.h>

using ev1wl::Bytes;

TEST(MidiWire, BleCcSkipsTimestampPair) {
  const Bytes raw = {static_cast<std::uint8_t>(0x80 | 0x20),
                     static_cast<std::uint8_t>(0x80 | 0x55), 0xB0, 11, 64};
  const auto msgs = ev1wl::extractMidiMessagesFromWireBuffer(raw);
  ASSERT_EQ(msgs.size(), 1u);
  EXPECT_EQ(msgs[0], (Bytes{0xB0, 11, 64}));
}

TEST(MidiWire, UsbCcPassesThrough) {
  const Bytes raw = {0xB0, 11, 64};
  const auto msgs = ev1wl::extractMidiMessagesFromWireBuffer(raw);
  ASSERT_EQ(msgs.size(), 1u);
  EXPECT_EQ(msgs[0], raw);
}

TEST(MidiWire, TwoCcInOneBleNotification) {
  const Bytes raw = {0x81, 0x82, 0xB0, 1, 2, 0xB0, 3, 4};
  const auto msgs = ev1wl::extractMidiMessagesFromWireBuffer(raw);
  ASSERT_EQ(msgs.size(), 2u);
  EXPECT_EQ(msgs[0], (Bytes{0xB0, 1, 2}));
  EXPECT_EQ(msgs[1], (Bytes{0xB0, 3, 4}));
}

TEST(MidiWire, SysexPreserved) {
  const Bytes raw = {0xF0, 0x41, 0x10, 0xF7};
  const auto msgs = ev1wl::extractMidiMessagesFromWireBuffer(raw);
  ASSERT_EQ(msgs.size(), 1u);
  EXPECT_EQ(msgs[0], raw);
}

TEST(MidiWire, BleMidiSysexDecoderReassembles) {
  ev1wl::BleMidiSysexDecoder decoder;
  // Header timestamp + sysex start across packets with timestamps before F0/F7
  const Bytes p1 = {0x80, 0x80, 0xF0, 0x41, 0x10};
  const Bytes p2 = {0x80, 0x41, 0x80, 0xF7};
  auto m1 = decoder.feed(p1);
  EXPECT_TRUE(m1.empty());
  auto m2 = decoder.feed(p2);
  ASSERT_EQ(m2.size(), 1u);
  EXPECT_EQ(m2[0], (Bytes{0xF0, 0x41, 0x10, 0x41, 0xF7}));
}
