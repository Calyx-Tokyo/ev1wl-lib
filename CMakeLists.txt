cmake_minimum_required(VERSION 3.20)
project(ev1wl VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(EV1WL_BUILD_EXAMPLES "Build ev1wl examples" ON)
option(BUILD_TESTING "Build ev1wl tests" ON)

add_library(ev1wl STATIC
  src/protocol.cpp
  src/parameters.cpp
  src/midi_wire.cpp
  src/smf.cpp
)
add_library(ev1wl::ev1wl ALIAS ev1wl)

target_include_directories(ev1wl
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(MSVC)
  target_compile_options(ev1wl PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(ev1wl PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GNUInstallDirs)
install(TARGETS ev1wl
  EXPORT ev1wlTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(DIRECTORY include/ev1wl DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(EXPORT ev1wlTargets
  FILE ev1wlTargets.cmake
  NAMESPACE ev1wl::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ev1wl
)

include(CMakePackageConfigHelpers)
configure_package_config_file(
  cmake/ev1wlConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/ev1wlConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ev1wl
)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/ev1wlConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion
)
install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/ev1wlConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/ev1wlConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/ev1wl
)

if(EV1WL_BUILD_EXAMPLES)
  add_executable(build_identity examples/build_identity.cpp)
  target_link_libraries(build_identity PRIVATE ev1wl)
endif()

if(BUILD_TESTING)
  enable_testing()
  add_subdirectory(tests)
endif()
