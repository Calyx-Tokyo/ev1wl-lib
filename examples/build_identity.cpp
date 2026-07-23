#include "ev1wl/ev1wl.hpp"

#include <cstdio>
#include <iostream>

int main() {
  using namespace ev1wl;

  const auto identity = Bytes(kIdentityRequest.begin(), kIdentityRequest.end());
  const auto rq1 = buildRq1(kVersionAddress, 3);
  const auto dt1 = buildDt1(kEditorCommunicationModeAddress, {0x01});

  std::printf("Identity Request (%zu bytes):", identity.size());
  for (auto b : identity) {
    std::printf(" %02X", b);
  }
  std::printf("\n");

  std::printf("RQ1 version (%zu bytes):", rq1.size());
  for (auto b : rq1) {
    std::printf(" %02X", b);
  }
  std::printf("\n");

  std::printf("DT1 editor mode (%zu bytes):", dt1.size());
  for (auto b : dt1) {
    std::printf(" %02X", b);
  }
  std::printf("\n");

  const auto parsed = parseDt1(dt1);
  std::cout << "Parsed DT1 address=0x" << std::hex << parsed.address << std::dec
            << " data_len=" << parsed.data.size() << '\n';
  return 0;
}
