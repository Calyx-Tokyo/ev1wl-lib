# EV-1-WL protocol evidence

## v0.2 evidence level

The following constants originate in the Calyx Tokyo `EV1WL-Editer`
implementation supplied with the EV-1-WL 1.10b update material:

- Roland manufacturer ID `0x41`, default device ID `0x10`
- model bytes `00 00 00 00 10`
- Total, Bluetooth, USB, and MIDI OUT address blocks
- editor communication, version, and battery addresses
- parameter offsets and accepted ranges

`ev1wl-lib` tests freeze the resulting complete RQ1/DT1 byte vectors and reject
bad model IDs, checksums, high-bit address fields, incomplete configurations,
out-of-range values, truncated responses, and failed read-back verification.

These fixtures have not been captured from a physical EV-1-WL in this release.
Applications enabling writes from v0.2 accept that limitation explicitly.
Physical acceptance should capture identity, all four RQ1 blocks, one reversible
field write/read-back over USB and BLE, cancellation, disconnect, power-cycle,
and proof that editor communication mode is cleared.

The firmware hashes in `ev1wl::firmware_validation` identify the supplied 1.10b
update set. The library validates those files but deliberately provides no API
that transmits firmware.
