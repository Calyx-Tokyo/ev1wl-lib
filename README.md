# ev1wl-lib

`ev1wl-lib` is a dependency-free C++17 library for the BOSS/Roland EV-1-WL
configuration protocol. It provides strict Roland RQ1/DT1 codecs, complete
parameter definitions, streaming USB/BLE-MIDI parsing, a fail-closed session,
and read-only firmware-file validation.

The project does not contain a GUI, firmware sender, BlueZ implementation, or
USB-MIDI backend. Platform applications implement `ev1wl::IMidiTransport` and
run the synchronous `ev1wl::Session` on their own worker.

## Targets

| CMake target | Responsibility |
| --- | --- |
| `ev1wl::protocol` | RQ1/DT1, parameters, USB/BLE-MIDI codec |
| `ev1wl::session` | identity, editor-mode lifecycle, read/diff/write/verify |
| `ev1wl::firmware_validation` | bounded SMF parse and reference-file validation |
| `ev1wl::ev1wl` | aggregate of all targets |

## Build and test

The default build performs no network access and does not build tests or
examples unless explicitly requested.

```bash
cmake -S . -B build \
  -DEV1WL_BUILD_TESTS=ON \
  -DEV1WL_BUILD_EXAMPLES=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## Install and consume

```bash
cmake --install build --prefix /your/prefix
```

```cmake
find_package(ev1wl 0.2 CONFIG REQUIRED)
target_link_libraries(your_app PRIVATE ev1wl::session)
```

```cpp
#include <ev1wl/ev1wl.hpp>

auto request = ev1wl::buildRq1(ev1wl::kVersionAddress, 3);
```

## Configuration safety

- A writable configuration must contain every known block and parameter.
- Session operations are single-flight and reject concurrent calls.
- Each write begins with a full read, writes changed fields only, and reads
  every written address back before reporting success.
- Editor communication mode is exited on success, failure, and cancellation.
- Transport-open, identity, checksum, range, timeout, and verification errors
  fail closed; defaults are never substituted for missing device data.
- Automatic connection-time or preset-time writes are intentionally absent.

## Protocol provenance

The v0.2 constants and fixtures were ported from the Calyx Tokyo
`EV1WL-Editer` reference implementation. They are not represented as an
official Roland MIDI implementation chart and were not accepted against
physical hardware as part of v0.2. See [protocol evidence](docs/protocol-evidence.md).

## License

MIT. See [LICENSE](LICENSE).
