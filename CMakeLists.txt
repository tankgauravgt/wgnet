cmake_minimum_required(VERSION 3.22)
project(wgnetMaintained VERSION 0.1.0 LANGUAGES CXX)

if (NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message (FATAL_ERROR "WGNet supports Linux only; other platforms are not supported.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Boost 1.83 REQUIRED COMPONENTS json program_options url system)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

# Shared library used by the agent daemon, the CLI and the relay.
add_subdirectory(wgnet-core)

# Node agent daemon (`wgnet-agent`).
add_subdirectory(wgnet-agent)

# Management CLI (`wgnet-cli`).
add_subdirectory(wgnet-cli)

# Relay service (`wgnet-relay`), a separate server binary that also uses core.
add_subdirectory(wgnet-relay)
