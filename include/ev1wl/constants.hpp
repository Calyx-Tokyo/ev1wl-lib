#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ev1wl {

inline constexpr std::uint8_t kRolandId = 0x41;
inline constexpr std::uint8_t kDeviceId = 0x10;
// Protocol fixture identifier supplied by the EV1WL-Editer reference project.
// This value has not been accepted against physical hardware in ev1wl-lib
// v0.2.0; consumers must not describe it as an official Roland specification.
inline constexpr std::array<std::uint8_t, 5> kModelId{{0x00, 0x00, 0x00, 0x00, 0x10}};
inline constexpr std::uint8_t kRq1 = 0x11;
inline constexpr std::uint8_t kDt1 = 0x12;

inline constexpr std::uint32_t kTotalBase = 0x10000000;
inline constexpr std::uint32_t kBluetoothBase = 0x10010000;
inline constexpr std::uint32_t kUsbBase = 0x10020000;
inline constexpr std::uint32_t kMidiOutBase = 0x10030000;

inline constexpr std::uint32_t kEditorCommunicationLevelAddress = 0x7F000000;
inline constexpr std::uint32_t kEditorCommunicationModeAddress = 0x7F000001;
inline constexpr std::uint32_t kRunningModeAddress = 0x7F000002;
inline constexpr std::uint32_t kEditorCommunicationRevisionAddress = 0x7F000003;
inline constexpr std::uint32_t kVersionAddress = 0x7F010001;
inline constexpr std::uint32_t kBatteryAddress = 0x7F000502;

inline constexpr std::array<std::uint8_t, 6> kIdentityRequest{{
    0xF0, 0x7E, kDeviceId, 0x06, 0x01, 0xF7}};

inline constexpr std::string_view kMidiServiceUuid =
    "03b80e5a-ede8-4b33-a751-6ce34ec4c700";
inline constexpr std::string_view kMidiCharacteristicUuid =
    "7772e5db-3868-4112-a1a9-f2669d106bf3";
inline constexpr std::string_view kExpectedDeviceName = "EV-1-WL";

inline constexpr int kMinRssiDbm = -80;
inline constexpr double kMinSysexDelayMs = 15.625;
inline constexpr int kDefaultBlePacketSize = 20;
inline constexpr double kInterPacketDelaySec = 0.002;

}  // namespace ev1wl
