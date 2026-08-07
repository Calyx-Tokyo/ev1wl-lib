cmake_minimum_required(VERSION 3.20)
project(ev1wl VERSION 0.2.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(EV1WL_BUILD_EXAMPLES "Build ev1wl examples" OFF)
option(EV1WL_BUILD_TESTS "Build ev1wl tests" OFF)

function(ev1wl_configure_target target)
  target_compile_features(${target} PUBLIC cxx_std_17)
  target_include_directories(${target}
    PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  )
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

add_library(ev1wl_protocol STATIC
  src/protocol.cpp
  src/parameters.cpp
  src/midi_wire.cpp
)
add_library(ev1wl::protocol ALIAS ev1wl_protocol)
set_target_properties(ev1wl_protocol PROPERTIES
  EXPORT_NAME protocol
  OUTPUT_NAME ev1wl-protocol
)
ev1wl_configure_target(ev1wl_protocol)

add_library(ev1wl_session STATIC src/session.cpp)
add_library(ev1wl::session ALIAS ev1wl_session)
set_target_properties(ev1wl_session PROPERTIES
  EXPORT_NAME session
  OUTPUT_NAME ev1wl-session
)
target_link_libraries(ev1wl_session PUBLIC ev1wl_protocol)
ev1wl_configure_target(ev1wl_session)

add_library(ev1wl_firmware_validation STATIC src/smf.cpp)
add_library(ev1wl::firmware_validation ALIAS ev1wl_firmware_validation)
set_target_properties(ev1wl_firmware_validation PROPERTIES
  EXPORT_NAME firmware_validation
  OUTPUT_NAME ev1wl-firmware-validation
)
target_include_directories(ev1wl_firmware_validation PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(ev1wl_firmware_validation PUBLIC ev1wl_protocol)
ev1wl_configure_target(ev1wl_firmware_validation)

add_library(ev1wl INTERFACE)
add_library(ev1wl::ev1wl ALIAS ev1wl)
set_target_properties(ev1wl PROPERTIES EXPORT_NAME ev1wl)
target_link_libraries(ev1wl INTERFACE
  ev1wl_protocol
  ev1wl_session
  ev1wl_firmware_validation
)

install(TARGETS
  ev1wl
  ev1wl_protocol
  ev1wl_session
  ev1wl_firmware_validation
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
  add_subdirectory(examples)
endif()

if(EV1WL_BUILD_TESTS)
  include(CTest)
  enable_testing()
  add_subdirectory(tests)
endif()
