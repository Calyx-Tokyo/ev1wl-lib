# Changelog

## 0.2.0

- Split protocol, session, and firmware-validation install targets.
- Added a pure C++17 transport contract and fail-closed configuration session.
- Added complete-snapshot validation and verified differential writes.
- Replaced the heuristic BLE-MIDI decoder with a bounded streaming parser and
  encoder supporting fragmentation and running status.
- Hardened protocol and SMF bounds, checksum, address, and file validation.
- Removed online test dependencies and disabled examples/tests by default.
- Added cross-platform CI, install-consumer verification, MIT licensing, and
  explicit protocol-provenance documentation.
