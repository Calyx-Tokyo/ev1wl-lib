# ev1wl-lib

C++17 static library for **EV-1-WL** Roland SysEx protocol helpers: RQ1/DT1, parameter tables, BLE MIDI wire decode, and SMF parse/validate.

Ported from [EV1WL-Editer](https://github.com/) `ev1wl/lib/protocol.py` and `smf.py`. **No transport, session, or UI.**

## Build

Requires CMake 3.20+ and a C++17 compiler.

```bash
cmake -B build -S .
cmake --build build
ctest --test-dir build --output-on-failure
```

Optional:

```bash
cmake -B build -S . -DEV1WL_BUILD_EXAMPLES=ON -DBUILD_TESTING=ON
cmake --build build
./build/examples/build_identity   # or build\examples\Debug\build_identity.exe on MSVC
```

## Consume from another project

```cmake
find_package(ev1wl CONFIG REQUIRED)
target_link_libraries(your_app PRIVATE ev1wl::ev1wl)
```

```cpp
#include "ev1wl/ev1wl.hpp"

auto msg = ev1wl::buildRq1(ev1wl::kVersionAddress, 3);
```

## Scope

| Included | Not included (later) |
|----------|----------------------|
| Roland SysEx RQ1/DT1 + checksum | BLE/USB transport |
| Parameter definitions, defaults, clamp, block addresses | `Ev1wlSession` |
| BLE MIDI wire split / SysEx decoder | UI / Qt |
| SMF parse + firmware update-set validation | Device discovery types |

Patch JSON dict helpers are intentionally omitted in this phase.

## Layout

- `include/ev1wl/` — public headers
- `src/` — implementation (`detail/sha256.hpp` is internal)
- `tests/` — GoogleTest (FetchContent)
- `examples/build_identity.cpp` — minimal RQ1/Identity sample
