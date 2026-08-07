cmake_minimum_required(VERSION 3.20)
project(ev1wl_consumer LANGUAGES CXX)

find_package(ev1wl 0.2 CONFIG REQUIRED)
add_executable(ev1wl_consumer main.cpp)
target_link_libraries(ev1wl_consumer PRIVATE ev1wl::session)
target_compile_features(ev1wl_consumer PRIVATE cxx_std_17)
