include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(ev1wl_tests
  test_protocol.cpp
  test_midi_wire.cpp
  test_smf.cpp
)
target_link_libraries(ev1wl_tests PRIVATE ev1wl GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(ev1wl_tests)
